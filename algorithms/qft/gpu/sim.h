#ifndef QFT_GPU_SIM_H
#define QFT_GPU_SIM_H

#include <vortex2.h>

#include "../../../shared/quantum_types.h"
#include "../../../shared/gate_types.h"

#include <cstdint>
#include <random>
#include <vector>

struct cpu_sim_stats {
    std::uint64_t state_index;
    state_t final_state; // Statevector before measurement.
};

class QftSimulator {
public:
    QftSimulator(state_t initial_state, std::mt19937& rng);
    ~QftSimulator();

    QftSimulator(const QftSimulator&) = delete;
    QftSimulator& operator=(const QftSimulator&) = delete;

    std::vector<cpu_sim_stats> run_ideal(
        std::uint64_t shots, const gate_list_t& gates);
    std::uint64_t last_device_cycles() const { return last_device_cycles_; }
    std::uint64_t device_clock_mhz() const { return device_clock_mhz_; }

private:
    const state_t starting_state;
    std::mt19937& rng;

    vx_device_h dev = nullptr;
    vx_queue_h queue = nullptr;
    vx_module_h module = nullptr;

    vx_kernel_h u1_kernel = nullptr;
    vx_kernel_h u2_kernel = nullptr;
    vx_kernel_h cx_kernel = nullptr;

    vx_buffer_h states_buffer = nullptr;
    std::uint64_t states_buffer_capacity_bytes = 0;
    std::uint64_t state_size = 0;
    std::uint32_t qubit_count = 0;
    std::uint32_t block_size = 0;
    std::uint64_t last_device_cycles_ = 0;
    std::uint64_t device_clock_mhz_ = 0;
};

#endif
