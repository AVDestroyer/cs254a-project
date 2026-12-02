#include "common.h"
#include "../cpu/reference.h"
#include "../../../simulator/benchmark.h"
#include "../../../simulator/gpu_tuning.h"
#include "../../../simulator/noise.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char** argv) {
    try {
        uint32_t qubits = 4;
        gpu_tuning_t tuning;
        noise_config_t noise;
        for (int index = 1; index < argc; ++index) {
            const std::string option(argv[index]);
            if (option.rfind("-n", 0) == 0) {
                qubits = parse_uint32(option.substr(2));
            } else if (!parse_noise_option(option, noise) &&
                       !parse_gpu_tuning_option(option, tuning)) {
                throw std::invalid_argument(
                    "usage: qft [-nQUBITS] [-bBLOCK] [-wWORK] [-sMODE] "
                    "[--noise1=P] [--noise2=P] [--shots=N] [--seed=S]");
            }
        }
        if (tuning.reduction_ctas != 0u || tuning.reduction_work_per_thread != 0u) {
            throw std::invalid_argument("reduction tuning applies only to Grover");
        }
        if (qubits < 1u || qubits > 20u) {
            throw std::invalid_argument("QUBITS must be between 1 and 20");
        }

        const uint32_t size = 1u << qubits;
        const uint32_t pairs = size / 2u;
        const state_t initial = make_qft_initial(qubits);
        if (noise.requested) {
            noise_report_t report;
            report.shots = noise.shots;
            constexpr double pi = 3.14159265358979323846;
            for (uint32_t shot = 0; shot < noise.shots; ++shot) {
                state_t cpu_state = initial;
                const auto cpu_start = std::chrono::steady_clock::now();
                uint64_t site = 0;
                for (uint32_t target = qubits; target-- > 0u;) {
                    apply_hadamard_cpu(cpu_state, target);
                    apply_pauli_cpu(cpu_state, sample_pauli(noise, shot, site++,
                        target, 0u, false));
                    for (uint32_t control = target; control-- > 0u;) {
                        const double angle = pi / static_cast<double>(1u << (target - control));
                        apply_controlled_phase_cpu(cpu_state, control, target,
                            static_cast<float>(std::cos(angle)), static_cast<float>(std::sin(angle)));
                        apply_pauli_cpu(cpu_state, sample_pauli(noise, shot, site++,
                            control, target, true));
                    }
                }
                for (uint32_t first = 0; first < qubits / 2u; ++first) {
                    const uint32_t second = qubits - first - 1u;
                    apply_swap_cpu(cpu_state, first, second);
                    apply_pauli_cpu(cpu_state, sample_pauli(noise, shot, site++,
                        first, second, true));
                }
                report.cpu_ms += std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - cpu_start).count();
                const uint64_t cpu_sites = site;
                report.sites += cpu_sites;

                vortex_runner_t runner(initial, tuning.submission);
                const uint32_t block = select_block(tuning, runner.hardware(), pairs);
                const uint32_t pair_grid = work_grid(pairs, block, tuning.work_per_thread);
                const uint32_t amplitude_grid = work_grid(size, block, tuning.work_per_thread);
                kernel_arg_t arg{};
                arg.state_size = size;
                arg.pair_count = pairs;
                site = 0;
                for (uint32_t target = qubits; target-- > 0u;) {
                    arg.state_addr = runner.state_address();
                    arg.op_type = QFT_HADAMARD;
                    arg.target_qubit = target;
                    runner.launch(arg, pair_grid, block);
                    pauli_error_t error = sample_pauli(noise, shot, site++, target, 0u, false);
                    if (error.active()) {
                        runner.apply_pauli(error, amplitude_grid, block);
                        ++report.noise_launches;
                    }
                    for (uint32_t control = target; control-- > 0u;) {
                        const double angle = pi / static_cast<double>(1u << (target - control));
                        arg.state_addr = runner.state_address();
                        arg.op_type = QFT_CONTROLLED_PHASE;
                        arg.other_qubit = control;
                        arg.cosine = static_cast<float>(std::cos(angle));
                        arg.sine = static_cast<float>(std::sin(angle));
                        runner.launch(arg, amplitude_grid, block);
                        error = sample_pauli(noise, shot, site++, control, target, true);
                        if (error.active()) {
                            runner.apply_pauli(error, amplitude_grid, block);
                            ++report.noise_launches;
                        }
                    }
                }
                for (uint32_t first = 0; first < qubits / 2u; ++first) {
                    const uint32_t second = qubits - first - 1u;
                    arg.state_addr = runner.state_address();
                    arg.op_type = QFT_SWAP;
                    arg.target_qubit = first;
                    arg.other_qubit = second;
                    runner.launch(arg, amplitude_grid, block);
                    const pauli_error_t error = sample_pauli(noise, shot, site++,
                        first, second, true);
                    if (error.active()) {
                        runner.apply_pauli(error, amplitude_grid, block);
                        ++report.noise_launches;
                    }
                }
                if (site != cpu_sites)
                    throw std::logic_error("QFT CPU/GPU noise schedules differ");
                const gpu_result_t gpu = runner.finish();
                report.total_launches += gpu.launches;
                report.cycles += gpu.device_cycles;
                report.clock_mhz = gpu.clock_mhz;
                report.max_error = std::max(report.max_error,
                    max_amplitude_error(gpu.state, cpu_state));
                report.max_norm_error = std::max(report.max_norm_error,
                    std::max(std::abs(state_norm(gpu.state) - 1.0),
                             std::abs(state_norm(cpu_state) - 1.0)));
                report.ensemble_tvd += probability_tvd(gpu.state, cpu_state);
                ++report.counts[sample_measurement(gpu.state, noise.seed, shot)];
            }
            const bool passed = report.max_error <= 5.0e-4 &&
                                report.max_norm_error <= 1.0e-3 &&
                                report.ensemble_tvd / noise.shots <= 5.0e-3;
            print_noise_report("qft", "after each H, controlled phase, and swap gate",
                               noise, report, passed);
            return passed ? EXIT_SUCCESS : EXIT_FAILURE;
        }
        const cpu_result_t cpu = benchmark_cpu(initial, [qubits](state_t& state) {
            run_qft_cpu(state, qubits);
        });

        vortex_runner_t runner(initial, tuning.submission);
        const vortex_hardware_t& hardware = runner.hardware();
        const uint32_t block = select_block(tuning, hardware, pairs);
        const uint32_t pair_grid = work_grid(pairs, block, tuning.work_per_thread);
        const uint32_t amplitude_grid = work_grid(size, block, tuning.work_per_thread);
        kernel_arg_t arg{};
        arg.state_addr = runner.state_address();
        arg.state_size = size;
        arg.pair_count = pairs;
        constexpr double pi = 3.14159265358979323846;

        std::cout << "QFT: " << qubits << " qubits, " << size
                  << " amplitudes, dense deterministic input\n"
                  << "Hardware configuration: " << hardware.cores << " cores x "
                  << hardware.warps_per_core << " warps x "
                  << hardware.threads_per_warp << " threads\n"
                  << "Launch configuration: " << pair_grid
                  << " pair CTAs, " << amplitude_grid << " amplitude CTAs x "
                  << block << " threads, approximately " << tuning.work_per_thread
                  << " items per thread; submission="
                  << submission_mode_name(tuning.submission) << '\n';
        for (uint32_t target = qubits; target-- > 0u;) {
            arg.op_type = QFT_HADAMARD;
            arg.target_qubit = target;
            runner.launch(arg, pair_grid, block);
            for (uint32_t control = target; control-- > 0u;) {
                const double angle = pi / static_cast<double>(
                    1u << (target - control));
                arg.op_type = QFT_CONTROLLED_PHASE;
                arg.other_qubit = control;
                arg.cosine = static_cast<float>(std::cos(angle));
                arg.sine = static_cast<float>(std::sin(angle));
                runner.launch(arg, amplitude_grid, block);
            }
        }
        for (uint32_t first = 0; first < qubits / 2u; ++first) {
            arg.op_type = QFT_SWAP;
            arg.target_qubit = first;
            arg.other_qubit = qubits - first - 1u;
            runner.launch(arg, amplitude_grid, block);
        }

        const gpu_result_t gpu = runner.finish();
        const double error = max_amplitude_error(gpu.state, cpu.state);
        const double norm = state_norm(gpu.state);
        const double dft_error = qubits <= 6u
                                     ? qft_dft_error(initial, gpu.state)
                                     : 0.0;
        if (qubits <= 6u) {
            std::cout << std::fixed << std::setprecision(6)
                      << "Direct DFT error: " << dft_error << '\n';
        }
        const bool passed = error <= 5.0e-4 &&
                            std::abs(norm - 1.0) <= 1.0e-3 &&
                            dft_error <= 5.0e-5;
        benchmark_report_t report{"qft", qubits, gpu.launches,
                                  cpu.median_ms, gpu.sim_wall_ms,
                                  gpu.device_cycles, gpu.clock_mhz,
                                  error, norm, passed};
        report.submission_mode = submission_mode_name(tuning.submission);
        report.block = block;
        report.work_per_thread = tuning.work_per_thread;
        report.host_prepare_ms = gpu.host_prepare_ms;
        report.host_submit_ms = gpu.host_submit_ms;
        report.queue_wait_ms = gpu.queue_wait_ms;
        report.queue_execution_ms = gpu.queue_execution_ms;
        print_benchmark_report(report);
        runner.dump_perf();
        return passed ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception& exception) {
        std::cerr << "Error: " << exception.what() << '\n';
        return EXIT_FAILURE;
    }
}
