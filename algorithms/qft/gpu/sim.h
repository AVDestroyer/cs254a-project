#ifndef QFT_GPU_SIM_H
#define QFT_GPU_SIM_H

#include <vortex2.h>

#include "../../../shared/quantum_types.h"
#include "../../../shared/gate_types.h"
#include "../../../shared/fusion.h"
#include "../../../tqsim/subcircuit.h"

#include <cstddef>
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
    std::vector<cpu_sim_stats> run_noisy(
        std::uint64_t shots, const gate_list_t& gates);
    std::vector<cpu_sim_stats> run_noisy_tqsim(
        const std::vector<SubcircuitConfig>& subcircuits,
        const gate_list_t& gates);
    std::vector<cpu_sim_stats> run_noisy_tqsim_fused(
        const std::vector<SubcircuitConfig>& subcircuits,
        const gate_list_t& gates,
        const std::vector<FusionResult>& fused_subcircuits);
    std::uint64_t last_device_cycles() const { return last_device_cycles_; }
    std::uint64_t device_clock_mhz() const { return device_clock_mhz_; }

private:
    void clear_prepared_unitaries();
    void prepare_unitaries(const gate_list_t& gates);
    void enqueue_gate(const Gate& gate, std::uint64_t states_addr,
                      std::uint32_t thread_count, std::uint32_t grid_size,
                      std::uint64_t mask_addr = 0);
    void run_noisy_gate_range(state_t& state, const gate_list_t& gates,
                              std::size_t first, std::size_t last);
    std::vector<cpu_sim_stats> run_noisy_batch(
        std::uint64_t shots, const gate_list_t& gates,
        std::size_t first, std::size_t last, const state_t& input);
    std::vector<cpu_sim_stats> simulate_subcircuits(
        const std::vector<SubcircuitConfig>& subcircuits,
        const gate_list_t& gates,
        const std::vector<FusionResult>* fused_subcircuits,
        const state_t& input,
        std::size_t depth, std::size_t first_gate);

    const state_t starting_state;
    std::mt19937& rng;

    vx_device_h dev = nullptr;
    vx_queue_h queue = nullptr;
    vx_module_h module = nullptr;

    vx_kernel_h u1_kernel = nullptr;
    vx_kernel_h u2_kernel = nullptr;
    vx_kernel_h cx_kernel = nullptr;
    vx_kernel_h unitary_kernel = nullptr;
    vx_kernel_h unitary_tcu_kernel = nullptr;
    vx_kernel_h unitary_tcu_sparse_kernel = nullptr;

    struct PreparedUnitary {
        const Gate* gate = nullptr;
        vx_buffer_h buffer = nullptr;
        std::uint64_t address = 0;
        state32_t data;
        bool sparse_two_qubit = false;
        vx_buffer_h sparse_buffer = nullptr;
        std::uint64_t sparse_address = 0;
        std::vector<std::uint8_t> sparse_data;
    };
    std::vector<PreparedUnitary> prepared_unitaries;

    vx_buffer_h states_buffer = nullptr;
    std::uint64_t states_buffer_capacity_bytes = 0;
    std::uint64_t state_size = 0;
    std::uint32_t qubit_count = 0;
    std::uint32_t block_size = 0;
    std::uint64_t last_device_cycles_ = 0;
    std::uint64_t device_clock_mhz_ = 0;
};

#endif
