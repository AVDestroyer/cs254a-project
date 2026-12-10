#pragma once

#include "../../../shared/gate_types.h"
#include "../../../shared/fusion.h"
#include "../../../tqsim/subcircuit.h"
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
    std::vector<cpu_sim_stats> run_ideal(std::uint64_t shots,
                                         const gate_list_t& gates);
    std::vector<cpu_sim_stats> run_noisy(std::uint64_t shots,
                                         const gate_list_t& gates);
    std::vector<cpu_sim_stats> run_noisy_tqsim(
        const std::vector<SubcircuitConfig>& subcircuits,
        const gate_list_t& gates);
    std::vector<cpu_sim_stats> run_noisy_tqsim_fused(
        const std::vector<SubcircuitConfig>& subcircuits,
        const gate_list_t& gates,
        const std::vector<FusionResult>& fused_subcircuits);

private:
    state_t starting_state;
    std::mt19937& rng;
};
