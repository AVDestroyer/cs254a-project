#ifndef QFT_GPU_SIM_H
#define QFT_GPU_SIM_H

#include <vortex2.h>

#include "../../../shared/quantum_types.h"
#include "../../../shared/gate_types.h"
#include "../../../tqsim/subcircuit.h"

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

struct cpu_sim_stats
{
    uint64_t state_index;
};

class QftSimulator
{
public:
    QftSimulator(const state32_t initial_state, std::mt19937 &rng);
    ~QftSimulator();

    QftSimulator(const QftSimulator &) = delete;
    QftSimulator &operator=(const QftSimulator &) = delete;

    std::vector<cpu_sim_stats> run_ideal(
        uint64_t shots, std::vector<Gate> gates);
    std::vector<cpu_sim_stats> run_noisy(
        uint64_t shots, std::vector<Gate> gates);
    std::vector<cpu_sim_stats> run_noisy_tqsim(
        const std::vector<SubcircuitConfig> &subcircuits,
        const std::vector<Gate> &gates);

private:
    const state32_t starting_state;
    std::mt19937 &rng;

    vx_device_h dev = nullptr;
    vx_queue_h queue = nullptr;
    vx_module_h module = nullptr;

    vx_kernel_h u1_kernel = nullptr;
    vx_kernel_h u2_kernel = nullptr;
    vx_kernel_h cx_kernel = nullptr;

    vx_buffer_h states_buffer = nullptr;
    uint64_t states_buffer_capacity_bytes = 0;
    uint64_t state_size = 0;
    uint32_t qubit_count = 0;
    uint32_t block_size;
};

#endif