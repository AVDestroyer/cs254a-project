#ifndef QUANTUM_SIMULATOR_QUANTUM_TYPES_H
#define QUANTUM_SIMULATOR_QUANTUM_TYPES_H

#include <cstdint>

struct complex_t {
    double real;
    double imag;
};

struct complex32_t {
    float real;
    float imag;
};

#ifndef GPU_KERNEL
#include <random>
#include <vector>

using state_t = std::vector<complex_t>;
using state32_t = std::vector<complex32_t>;
using unitary_t = std::vector<std::vector<complex_t>>; // matrix[row][column]

// Sample a computational-basis outcome without changing the statevector.
std::uint64_t sample_state(const state_t& state_vector, std::mt19937& rng);
#endif

#endif
