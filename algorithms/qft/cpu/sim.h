#include "../../../shared/quantum_types.h"
#include "../../../shared/gate_types.h"
#include "../../../tqsim/subcircuit.h"
#include <cstdint>
#include <random>
struct cpu_sim_stats
{
    uint64_t state_index; // The "observed state" of the simulation
    state_t final_state;   // Statevector immediately before the final measurement
};

class QftSimulator
{
public:
    QftSimulator(const state_t initial_state, std::mt19937 &rng);
    std::vector<cpu_sim_stats> run_noiseless(uint64_t shots, std::vector<Gate> gates);
    std::vector<cpu_sim_stats> run_noisy(uint64_t shots, std::vector<Gate> gates);
    std::vector<cpu_sim_stats> run_noisy_tqsim(const std::vector<SubcircuitConfig> &subcircuits, const std::vector<Gate> &gates);

private:
    const state_t starting_state;
    std::mt19937 &rng;
};
