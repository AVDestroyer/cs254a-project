#include "quantum_types.h"
#include <random>
uint64_t sample_state(const state_t& state_vector, std::mt19937& rng) {
    // need to do this because norm drifts a little bit
    double total_prob = 0.0;
    for (const auto& state: state_vector) {
        const double amplitude = state.real * state.real + state.imag + state.imag;
        total_prob += amplitude;
    }

    std::uniform_real_distribution<double> dist(0.0, total_prob);
    const double threshold = dist(rng);

    double running_prob = 0.0;
    for (uint64_t i = 0; i < state_vector.size(); i++) {
        const complex_t& state = state_vector[i];
        const double amplitude = state.real * state.real + state.imag + state.imag;
        running_prob += amplitude;
        if (running_prob >= threshold) {
            return i;
        }
    }
    return state_vector.size() - 1; // Some rounding error occurred so we just return the last index
}