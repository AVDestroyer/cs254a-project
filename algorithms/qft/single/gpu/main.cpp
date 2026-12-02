#include "common.h"
#include "../cpu/reference.h"
#include "../../../../simulator/benchmark.h"
#include "../../../../simulator/gpu_tuning.h"
#include "../../../../simulator/noise.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

struct qft_launch_stats_t {
    uint64_t sites = 0;
    uint64_t noise_launches = 0;
    uint32_t fused_stages = 0;
    uint32_t fallback_stages = 0;
    uint64_t phase_table_bytes = 0;
    double phase_setup_ms = 0.0;
};

// Enqueue the same QFT operation list in either mode. Noise is sampled at the
// original gate sites, including sites hidden inside a fused stage.
qft_launch_stats_t enqueue_qft(vortex_runner_t& runner, uint32_t qubits,
                               uint32_t block, uint32_t work, bool fused,
                               const noise_config_t* noise = nullptr,
                               uint32_t shot = 0u) {
    constexpr double pi = 3.14159265358979323846;
    const uint32_t size = 1u << qubits;
    const uint32_t pairs = size / 2u;
    const uint32_t pair_grid = work_grid(pairs, block, work);
    const uint32_t amplitude_grid = work_grid(size, block, work);
    qft_launch_stats_t stats;
    uint64_t phase_address = 0;
    vx_kernel_h fused_kernel = nullptr;
    if (fused && qubits > 1u) {
        const auto setup_start = std::chrono::steady_clock::now();
        const uint32_t phase_count = 1u << (qubits - 1u);
        std::vector<complex_t> phases(phase_count);
        for (uint32_t index = 0; index < phase_count; ++index) {
            const double angle = pi * static_cast<double>(index) /
                                 static_cast<double>(phase_count);
            phases[index] = {static_cast<float>(std::cos(angle)),
                             static_cast<float>(std::sin(angle))};
        }
        stats.phase_table_bytes = static_cast<uint64_t>(phase_count) * sizeof(complex_t);
        vx_buffer_h phase_buffer = runner.create_buffer(stats.phase_table_bytes);
        phase_address = runner.buffer_address(phase_buffer);
        runner.upload_before_launch(phase_buffer, phases.data(), stats.phase_table_bytes);
        fused_kernel = runner.get_kernel("qft_fused_stage");
        stats.phase_setup_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - setup_start).count();
    }

    auto site_error = [&](uint32_t first, uint32_t second, bool two_qubit) {
        if (noise == nullptr) return pauli_error_t{};
        return sample_pauli(*noise, shot, stats.sites++, first, second, two_qubit);
    };
    auto apply_error = [&](const pauli_error_t& error) {
        if (!error.active()) return;
        runner.apply_pauli(error, amplitude_grid, block);
        ++stats.noise_launches;
    };

    kernel_arg_t arg{};
    arg.state_size = size;
    arg.pair_count = pairs;
    for (uint32_t target = qubits; target-- > 0u;) {
        if (fused && target > 0u) {
            std::vector<pauli_error_t> errors;
            if (noise != nullptr) {
                errors.reserve(target + 1u);
                errors.push_back(site_error(target, 0u, false));
                for (uint32_t control = target; control-- > 0u;)
                    errors.push_back(site_error(control, target, true));
            }
            bool internal_error = false;
            for (uint32_t index = 0; index + 1u < errors.size(); ++index)
                internal_error = internal_error || errors[index].active();
            if (!internal_error) {
                const fused_stage_arg_t stage{runner.state_address(), phase_address,
                    pairs, target, qubits - 1u - target};
                runner.launch_kernel(fused_kernel, stage, pair_grid, block);
                ++stats.fused_stages;
                if (!errors.empty()) apply_error(errors.back());
                continue;
            }
            ++stats.fallback_stages;
            arg.state_addr = runner.state_address();
            arg.op_type = QFT_HADAMARD;
            arg.target_qubit = target;
            runner.launch(arg, pair_grid, block);
            apply_error(errors[0]);
            for (uint32_t control = target; control-- > 0u;) {
                const double angle = pi / static_cast<double>(1u << (target - control));
                arg.state_addr = runner.state_address();
                arg.op_type = QFT_CONTROLLED_PHASE;
                arg.other_qubit = control;
                arg.cosine = static_cast<float>(std::cos(angle));
                arg.sine = static_cast<float>(std::sin(angle));
                runner.launch(arg, amplitude_grid, block);
                apply_error(errors[target - control]);
            }
            continue;
        }

        arg.state_addr = runner.state_address();
        arg.op_type = QFT_HADAMARD;
        arg.target_qubit = target;
        runner.launch(arg, pair_grid, block);
        apply_error(site_error(target, 0u, false));
        for (uint32_t control = target; control-- > 0u;) {
            const double angle = pi / static_cast<double>(1u << (target - control));
            arg.state_addr = runner.state_address();
            arg.op_type = QFT_CONTROLLED_PHASE;
            arg.other_qubit = control;
            arg.cosine = static_cast<float>(std::cos(angle));
            arg.sine = static_cast<float>(std::sin(angle));
            runner.launch(arg, amplitude_grid, block);
            apply_error(site_error(control, target, true));
        }
    }
    for (uint32_t first = 0; first < qubits / 2u; ++first) {
        const uint32_t second = qubits - first - 1u;
        arg.state_addr = runner.state_address();
        arg.op_type = QFT_SWAP;
        arg.target_qubit = first;
        arg.other_qubit = second;
        runner.launch(arg, amplitude_grid, block);
        apply_error(site_error(first, second, true));
    }
    return stats;
}

int main(int argc, char** argv) {
    try {
        uint32_t qubits = 4;
        gpu_tuning_t tuning;
        noise_config_t noise;
        bool fused = false;
        for (int index = 1; index < argc; ++index) {
            const std::string option(argv[index]);
            if (option.rfind("-n", 0) == 0) {
                qubits = parse_uint32(option.substr(2));
            } else if (option == "--fused") {
                fused = true;
            } else if (!parse_noise_option(option, noise) &&
                       !parse_gpu_tuning_option(option, tuning)) {
                throw std::invalid_argument(
                    "usage: qft [-nQUBITS] [-bBLOCK] [-wWORK] [-sMODE] "
                    "[--fused] [--noise1=P] [--noise2=P] [--shots=N] [--seed=S]");
            }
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
                const qft_launch_stats_t launch_stats = enqueue_qft(runner, qubits,
                    block, tuning.work_per_thread, fused, &noise, shot);
                if (launch_stats.sites != cpu_sites)
                    throw std::logic_error("QFT CPU/GPU noise schedules differ");
                report.noise_launches += launch_stats.noise_launches;
                report.fused_stages += launch_stats.fused_stages;
                report.fallback_stages += launch_stats.fallback_stages;
                report.lookup_bytes += launch_stats.phase_table_bytes;
                report.host_setup_ms += launch_stats.phase_setup_ms;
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
            print_noise_report(fused ? "qft_fused" : "qft",
                               "after each H, controlled phase, and swap gate",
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

        std::cout << "QFT (" << (fused ? "fused stages" : "unfused") << "): "
                  << qubits << " qubits, " << size
                  << " amplitudes, dense deterministic input\n"
                  << "Hardware configuration: " << hardware.cores << " cores x "
                  << hardware.warps_per_core << " warps x "
                  << hardware.threads_per_warp << " threads\n"
                  << "Launch configuration: " << pair_grid
                  << " pair CTAs, " << amplitude_grid << " amplitude CTAs x "
                  << block << " threads, approximately " << tuning.work_per_thread
                  << " items per thread; submission="
                  << submission_mode_name(tuning.submission) << '\n';
        const qft_launch_stats_t launch_stats = enqueue_qft(runner, qubits,
            block, tuning.work_per_thread, fused);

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
        benchmark_report_t report{fused ? "qft_fused" : "qft", qubits, gpu.launches,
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
        report.fused_stages = launch_stats.fused_stages;
        report.fallback_stages = launch_stats.fallback_stages;
        report.lookup_bytes = launch_stats.phase_table_bytes;
        report.host_setup_ms = launch_stats.phase_setup_ms;
        print_benchmark_report(report);
        runner.dump_perf();
        return passed ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception& exception) {
        std::cerr << "Error: " << exception.what() << '\n';
        return EXIT_FAILURE;
    }
}
