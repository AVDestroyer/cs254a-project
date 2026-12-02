#include "common.h"
#include "../cpu/reference.h"
#include "../../../../simulator/gpu_tuning.h"
#include "../../../../simulator/vortex_runner.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

enum class batch_method_t { serial, manual, ell };

struct batch_gpu_result_t {
    state_t packed_state;
    uint64_t cycles = 0;
    uint64_t clock_mhz = 0;
    uint64_t launches = 0;
    uint64_t operator_bytes = 0;
    double setup_ms = 0.0;
    double packing_ms = 0.0;
    double sim_wall_ms = 0.0;
    double host_total_ms = 0.0;
};

static std::vector<complex_t> make_phase_table(uint32_t qubits) {
    constexpr double pi = 3.14159265358979323846;
    const uint32_t count = 1u << (qubits - 1u);
    std::vector<complex_t> phases(count);
    for (uint32_t index = 0; index < count; ++index) {
        const double angle = pi * static_cast<double>(index) / count;
        phases[index] = {static_cast<float>(std::cos(angle)),
                         static_cast<float>(std::sin(angle))};
    }
    return phases;
}

static double elapsed_ms(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
}

static batch_gpu_result_t run_serial(const qft_batch_t& inputs, uint32_t qubits,
                                     const gpu_tuning_t& tuning) {
    const auto total_start = std::chrono::steady_clock::now();
    const uint32_t size = 1u << qubits;
    const uint32_t pairs = size / 2u;
    const auto phases = make_phase_table(qubits);
    qft_batch_t outputs;
    outputs.reserve(inputs.size());
    batch_gpu_result_t result;
    for (const state_t& input : inputs) {
        vortex_runner_t runner(input, tuning.submission);
        const uint32_t block = select_block(tuning, runner.hardware(), pairs);
        const uint32_t pair_grid = work_grid(pairs, block, tuning.work_per_thread);
        const uint32_t amplitude_grid = work_grid(size, block, tuning.work_per_thread);
        const auto setup_start = std::chrono::steady_clock::now();
        vx_buffer_h phase_buffer = runner.create_buffer(phases.size() * sizeof(complex_t));
        runner.upload_before_launch(phase_buffer, phases.data(),
                                    phases.size() * sizeof(complex_t));
        const uint64_t phase_address = runner.buffer_address(phase_buffer);
        const vx_kernel_h fused_kernel = runner.get_kernel("qft_fused_stage");
        result.setup_ms += elapsed_ms(setup_start);
        result.operator_bytes += phases.size() * sizeof(complex_t);

        kernel_arg_t arg{};
        arg.state_size = size;
        arg.pair_count = pairs;
        for (uint32_t target = qubits; target-- > 0u;) {
            if (target > 0u) {
                const fused_stage_arg_t stage{runner.state_address(), phase_address,
                    pairs, target, qubits - 1u - target};
                runner.launch_kernel(fused_kernel, stage, pair_grid, block);
            } else {
                arg.state_addr = runner.state_address();
                arg.target_qubit = target;
                arg.op_type = QFT_HADAMARD;
                runner.launch(arg, pair_grid, block);
            }
        }
        for (uint32_t first = 0; first < qubits / 2u; ++first) {
            arg.state_addr = runner.state_address();
            arg.target_qubit = first;
            arg.other_qubit = qubits - first - 1u;
            arg.op_type = QFT_SWAP;
            runner.launch(arg, amplitude_grid, block);
        }
        gpu_result_t gpu = runner.finish();
        result.cycles += gpu.device_cycles;
        result.launches += gpu.launches;
        result.sim_wall_ms += gpu.sim_wall_ms;
        result.clock_mhz = gpu.clock_mhz;
        outputs.push_back(std::move(gpu.state));
    }
    result.packed_state = pack_amplitude_major(outputs);
    result.host_total_ms = elapsed_ms(total_start);
    return result;
}

static batch_gpu_result_t run_manual(const qft_batch_t& inputs, uint32_t qubits,
                                     const gpu_tuning_t& tuning) {
    const auto total_start = std::chrono::steady_clock::now();
    batch_gpu_result_t result;
    const auto packing_start = std::chrono::steady_clock::now();
    state_t packed = pack_amplitude_major(inputs);
    result.packing_ms = elapsed_ms(packing_start);
    const uint32_t size = 1u << qubits;
    const uint32_t pairs = size / 2u;
    const uint32_t batch_size = static_cast<uint32_t>(inputs.size());
    vortex_runner_t runner(packed, tuning.submission);
    const uint32_t block = select_block(tuning, runner.hardware(), pairs * batch_size);
    const uint32_t pair_grid = work_grid(pairs * batch_size, block, tuning.work_per_thread);
    const uint32_t amplitude_grid = work_grid(size * batch_size, block, tuning.work_per_thread);
    const auto setup_start = std::chrono::steady_clock::now();
    const auto phases = make_phase_table(qubits);
    vx_buffer_h phase_buffer = runner.create_buffer(phases.size() * sizeof(complex_t));
    runner.upload_before_launch(phase_buffer, phases.data(),
                                phases.size() * sizeof(complex_t));
    const uint64_t phase_address = runner.buffer_address(phase_buffer);
    const vx_kernel_h manual_kernel = runner.get_kernel("qft_batch_manual");
    result.setup_ms = elapsed_ms(setup_start);
    result.operator_bytes = phases.size() * sizeof(complex_t);

    qft_batch_manual_arg_t arg{};
    arg.state_addr = runner.state_address();
    arg.phase_addr = phase_address;
    arg.amplitude_count = size;
    arg.pair_count = pairs;
    arg.batch_size = batch_size;
    for (uint32_t target = qubits; target-- > 0u;) {
        arg.op_type = QFT_BATCH_STAGE;
        arg.target_qubit = target;
        arg.phase_shift = qubits - 1u - target;
        runner.launch_kernel(manual_kernel, arg, pair_grid, block);
    }
    for (uint32_t first = 0; first < qubits / 2u; ++first) {
        arg.op_type = QFT_BATCH_SWAP;
        arg.target_qubit = first;
        arg.other_qubit = qubits - first - 1u;
        runner.launch_kernel(manual_kernel, arg, amplitude_grid, block);
    }
    gpu_result_t gpu = runner.finish();
    result.packed_state = std::move(gpu.state);
    result.cycles = gpu.device_cycles;
    result.clock_mhz = gpu.clock_mhz;
    result.launches = gpu.launches;
    result.sim_wall_ms = gpu.sim_wall_ms;
    result.host_total_ms = elapsed_ms(total_start);
    return result;
}

struct ell_matrix_t {
    std::vector<uint32_t> columns;
    std::vector<complex_t> values;
};

static ell_matrix_t make_stage_ell(uint32_t qubits, uint32_t target) {
    constexpr double pi = 3.14159265358979323846;
    constexpr float inverse_sqrt_two = 0.7071067811865475f;
    const uint32_t size = 1u << qubits;
    const uint32_t mask = 1u << target;
    ell_matrix_t matrix{{}, {}};
    matrix.columns.resize(2u * size);
    matrix.values.resize(2u * size);
    for (uint32_t row = 0; row < size; ++row) {
        const uint32_t zero = row & ~mask;
        const uint32_t one = zero | mask;
        matrix.columns[2u * row] = zero;
        matrix.columns[2u * row + 1u] = one;
        if ((row & mask) == 0u) {
            matrix.values[2u * row] = {inverse_sqrt_two, 0.0f};
            matrix.values[2u * row + 1u] = {inverse_sqrt_two, 0.0f};
        } else {
            const uint32_t low = row & (mask - 1u);
            const double angle = pi * static_cast<double>(low) /
                                 static_cast<double>(mask);
            const float real = static_cast<float>(std::cos(angle)) * inverse_sqrt_two;
            const float imag = static_cast<float>(std::sin(angle)) * inverse_sqrt_two;
            matrix.values[2u * row] = {real, imag};
            matrix.values[2u * row + 1u] = {-real, -imag};
        }
    }
    return matrix;
}

static ell_matrix_t make_swap_ell(uint32_t qubits, uint32_t first,
                                  uint32_t second) {
    const uint32_t size = 1u << qubits;
    const uint32_t first_mask = 1u << first;
    const uint32_t second_mask = 1u << second;
    ell_matrix_t matrix{{}, {}};
    matrix.columns.resize(2u * size);
    matrix.values.resize(2u * size);
    for (uint32_t row = 0; row < size; ++row) {
        const bool different = ((row & first_mask) != 0u) !=
                               ((row & second_mask) != 0u);
        matrix.columns[2u * row] = different ? row ^ first_mask ^ second_mask : row;
        matrix.columns[2u * row + 1u] = UINT32_MAX;
        matrix.values[2u * row] = {1.0f, 0.0f};
    }
    return matrix;
}

struct ell_device_matrix_t {
    uint64_t columns_addr = 0;
    uint64_t values_addr = 0;
};

static ell_device_matrix_t upload_ell(vortex_runner_t& runner,
                                       const ell_matrix_t& matrix,
                                       uint64_t& operator_bytes) {
    const uint64_t column_bytes = matrix.columns.size() * sizeof(uint32_t);
    const uint64_t value_bytes = matrix.values.size() * sizeof(complex_t);
    vx_buffer_h columns = runner.create_buffer(column_bytes);
    vx_buffer_h values = runner.create_buffer(value_bytes);
    runner.upload_before_launch(columns, matrix.columns.data(), column_bytes);
    runner.upload_before_launch(values, matrix.values.data(), value_bytes);
    operator_bytes += column_bytes + value_bytes;
    return {runner.buffer_address(columns), runner.buffer_address(values)};
}

static batch_gpu_result_t run_ell(const qft_batch_t& inputs, uint32_t qubits,
                                  const gpu_tuning_t& tuning) {
    const auto total_start = std::chrono::steady_clock::now();
    batch_gpu_result_t result;
    const auto packing_start = std::chrono::steady_clock::now();
    state_t packed = pack_amplitude_major(inputs);
    result.packing_ms = elapsed_ms(packing_start);
    const uint32_t size = 1u << qubits;
    const uint32_t batch_size = static_cast<uint32_t>(inputs.size());
    const uint32_t operation_count = qubits + qubits / 2u;
    const uint64_t expected_ell_bytes = static_cast<uint64_t>(operation_count) *
        size * 2u * (sizeof(uint32_t) + sizeof(complex_t));
    if (expected_ell_bytes > 256ull * 1024ull * 1024ull)
        throw std::invalid_argument("ELL operators exceed the 256 MiB materialization cap");
    vortex_runner_t runner(packed, tuning.submission);
    const uint32_t block = select_block(tuning, runner.hardware(), size * batch_size);
    const uint32_t grid = work_grid(size * batch_size, block, tuning.work_per_thread);
    const auto setup_start = std::chrono::steady_clock::now();
    std::vector<ell_device_matrix_t> matrices;
    matrices.reserve(operation_count);
    for (uint32_t target = qubits; target-- > 0u;)
        matrices.push_back(upload_ell(runner, make_stage_ell(qubits, target),
                                      result.operator_bytes));
    for (uint32_t first = 0; first < qubits / 2u; ++first)
        matrices.push_back(upload_ell(runner,
            make_swap_ell(qubits, first, qubits - first - 1u), result.operator_bytes));
    const vx_kernel_h ell_kernel = runner.get_kernel("qft_batch_ell");
    vx_buffer_h alternate = runner.create_buffer(packed.size() * sizeof(complex_t));
    result.setup_ms = elapsed_ms(setup_start);

    qft_batch_ell_arg_t arg{};
    arg.amplitude_count = size;
    arg.batch_size = batch_size;
    for (const ell_device_matrix_t& matrix : matrices) {
        arg.input_addr = runner.state_address();
        arg.output_addr = runner.buffer_address(alternate);
        arg.columns_addr = matrix.columns_addr;
        arg.values_addr = matrix.values_addr;
        runner.launch_kernel(ell_kernel, arg, grid, block);
        runner.swap_state_buffer(alternate);
    }
    gpu_result_t gpu = runner.finish();
    result.packed_state = std::move(gpu.state);
    result.cycles = gpu.device_cycles;
    result.clock_mhz = gpu.clock_mhz;
    result.launches = gpu.launches;
    result.sim_wall_ms = gpu.sim_wall_ms;
    result.host_total_ms = elapsed_ms(total_start);
    return result;
}

int main(int argc, char** argv) {
    try {
        uint32_t qubits = 6u;
        uint32_t batch_size = 4u;
        batch_method_t method = batch_method_t::serial;
        gpu_tuning_t tuning;
        for (int index = 1; index < argc; ++index) {
            const std::string option(argv[index]);
            if (option.rfind("-n", 0) == 0) {
                qubits = parse_uint32(option.substr(2));
            } else if (option.rfind("-B", 0) == 0) {
                batch_size = parse_uint32(option.substr(2));
            } else if (option == "-mserial") {
                method = batch_method_t::serial;
            } else if (option == "-mmanual") {
                method = batch_method_t::manual;
            } else if (option == "-mell") {
                method = batch_method_t::ell;
            } else if (!parse_gpu_tuning_option(option, tuning)) {
                throw std::invalid_argument("usage: qft_batch -nQUBITS -BBATCH "
                    "-mserial|manual|ell [-bBLOCK] [-wWORK] [-sMODE]");
            }
        }
        if (qubits < 1u || qubits > 20u || batch_size < 1u || batch_size > 64u)
            throw std::invalid_argument("qubits must be 1..20 and batch size 1..64");
        if (static_cast<uint64_t>(1u << qubits) * batch_size * sizeof(complex_t) >
            256ull * 1024ull * 1024ull)
            throw std::invalid_argument("batch state exceeds the 256 MiB cap");

        const qft_batch_t inputs = make_qft_batch(qubits, batch_size);
        qft_batch_t expected;
        const double cpu_ms = benchmark_qft_batch_cpu(inputs, qubits, expected);
        batch_gpu_result_t gpu;
        const char* method_name = nullptr;
        switch (method) {
        case batch_method_t::serial:
            method_name = "serial";
            gpu = run_serial(inputs, qubits, tuning);
            break;
        case batch_method_t::manual:
            method_name = "manual";
            gpu = run_manual(inputs, qubits, tuning);
            break;
        case batch_method_t::ell:
            method_name = "ell";
            gpu = run_ell(inputs, qubits, tuning);
            break;
        }
        const double error = max_batch_error(gpu.packed_state, expected);
        const double norm_error = max_batch_norm_error(gpu.packed_state, batch_size);
        const bool passed = error <= 5.0e-4 && norm_error <= 1.0e-3;
        const double modeled_ms = static_cast<double>(gpu.cycles) /
                                  (static_cast<double>(gpu.clock_mhz) * 1000.0);
        std::cout << std::fixed << std::setprecision(9)
                  << "QFT batch: " << qubits << " qubits x " << batch_size
                  << " states; method=" << method_name << '\n'
                  << "CPU batch median: " << cpu_ms << " ms\n"
                  << "Modeled GPU device time: " << modeled_ms << " ms\n"
                  << "GPU launches: " << gpu.launches << '\n'
                  << "Operator bytes uploaded: " << gpu.operator_bytes << '\n'
                  << "Host operator setup: " << gpu.setup_ms << " ms\n"
                  << "Host packing: " << gpu.packing_ms << " ms\n"
                  << "SimX path wall time: " << gpu.host_total_ms << " ms\n"
                  << "Maximum amplitude error: " << error << '\n'
                  << "Maximum norm error: " << norm_error << '\n'
                  << "BATCH_JSON: {\"qubits\":" << qubits
                  << ",\"batch_size\":" << batch_size
                  << ",\"method\":\"" << method_name << '"'
                  << ",\"cpu_median_ms\":" << cpu_ms
                  << ",\"device_cycles\":" << gpu.cycles
                  << ",\"clock_mhz\":" << gpu.clock_mhz
                  << ",\"modeled_device_ms\":" << modeled_ms
                  << ",\"launches\":" << gpu.launches
                  << ",\"operator_bytes\":" << gpu.operator_bytes
                  << ",\"host_setup_ms\":" << gpu.setup_ms
                  << ",\"host_packing_ms\":" << gpu.packing_ms
                  << ",\"sim_wall_ms\":" << gpu.sim_wall_ms
                  << ",\"host_total_ms\":" << gpu.host_total_ms
                  << ",\"max_error\":" << error
                  << ",\"max_norm_error\":" << norm_error
                  << ",\"passed\":" << (passed ? "true" : "false")
                  << "}\n" << (passed ? "PASSED\n" : "FAILED\n");
        return passed ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
