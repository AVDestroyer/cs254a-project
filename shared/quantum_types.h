#ifndef QUANTUM_SIMULATOR_QUANTUM_TYPES_H
#define QUANTUM_SIMULATOR_QUANTUM_TYPES_H

#include <vector>
#include <random>
struct complex_t {
    double real;
    double imag;
};
using state_t = std::vector<complex_t>;

/**
 * Probabilistically returns the index of the basis composing the state vector.
 * For example, for a state vector [0,1,0,0], we choose with probability 1 index 1,
 * corresponding to |01>.
 */
uint64_t sample_state(const state_t& state_vector, std::mt19937& rng);
#endif /* QUANTUM_SIMULATOR_QUANTUM_TYPES_H */