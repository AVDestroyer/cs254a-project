#ifndef QUANTUM_SIMULATOR_QUANTUM_TYPES_H
#define QUANTUM_SIMULATOR_QUANTUM_TYPES_H

#include <cstdint>
#include <random>
#include <vector>

struct complex_t {
    double real;
    double imag;
};
using state_t = std::vector<complex_t>;
using unitary_t = std::vector<std::vector<complex_t>>; // matrix[row][column]

// Sample a computational-basis outcome without changing the statevector.
std::uint64_t sample_state(const state_t& state_vector, std::mt19937& rng);

#endif
