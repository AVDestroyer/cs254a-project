#ifndef QUANTUM_SIMULATOR_SUBCIRCUIT_H
#define QUANTUM_SIMULATOR_SUBCIRCUIT_H
#include <vector>
#include "../shared/gate_types.h"

struct SubcircuitConfig {
    uint64_t shot_count;
    uint64_t gate_count;
};
std::vector<SubcircuitConfig> computeSubcircuits(
    const std::vector<Gate>& gates,
    uint64_t total_shots,
    double single_error_rate,
    double two_error_rate,
    uint64_t min_gates = 50,
    uint64_t max_subcircs = 10
);

#endif // QUANTUM_SIMULATOR_SUBCIRCUIT_H