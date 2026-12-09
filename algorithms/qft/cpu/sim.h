#include "../../../shared/quantum_types.h"
#include "../../../shared/gate_types.h"
#include "../../../tqsim/subcircuit.h"
#include <cstdint>
struct cpu_sim_stats {
    double elapsed_time_ns;
    double error;
    state_t result_state;
};

class QftSimulator
{
public:
    QftSimulator(const state_t initial_state);
    std::vector<cpu_sim_stats> run (uint64_t shots, std::vector<Gate> gates);
    std::vector<cpu_sim_stats> run_tqsim (const std::vector<SubcircuitConfig>& subcircuits, const std::vector<Gate>& gates);
private:
    const state_t starting_state;
};