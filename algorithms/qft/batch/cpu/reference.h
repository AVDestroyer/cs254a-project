#ifndef QFT_BATCH_CPU_REFERENCE_H
#define QFT_BATCH_CPU_REFERENCE_H

#include "../../single/cpu/reference.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <vector>

using qft_batch_t = std::vector<state_t>;

inline qft_batch_t make_qft_batch(uint32_t qubits, uint32_t batch_size) {
    qft_batch_t states;
    states.reserve(batch_size);
    for (uint32_t batch = 0; batch < batch_size; ++batch) {
        states.push_back(make_qft_initial(qubits,
            0x254a2026u + 0x9e3779b9u * batch));
    }
    return states;
}

inline double benchmark_qft_batch_cpu(const qft_batch_t& initial,
                                      uint32_t qubits, qft_batch_t& expected) {
    qft_batch_t warmup = initial;
    for (state_t& state : warmup)
        run_qft_cpu(state, qubits);
    volatile double checksum = 0.0;
    for (const state_t& state : warmup)
        for (const complex_t& amplitude : state)
            checksum += amplitude.real + amplitude.imag;

    std::vector<double> times;
    times.reserve(5);
    for (uint32_t repeat = 0; repeat < 5u; ++repeat) {
        qft_batch_t states = initial;
        const auto start = std::chrono::steady_clock::now();
        for (state_t& state : states)
            run_qft_cpu(state, qubits);
        const auto stop = std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double, std::milli>(stop - start).count());
        for (const state_t& state : states)
            for (const complex_t& amplitude : state)
                checksum += amplitude.real + amplitude.imag;
        if (repeat == 0u) expected = std::move(states);
    }
    (void)checksum;
    std::sort(times.begin(), times.end());
    return times[times.size() / 2u];
}

inline state_t pack_amplitude_major(const qft_batch_t& states) {
    const uint32_t batch_size = static_cast<uint32_t>(states.size());
    const uint32_t amplitudes = static_cast<uint32_t>(states.front().size());
    state_t packed(static_cast<std::size_t>(amplitudes) * batch_size);
    for (uint32_t amplitude = 0; amplitude < amplitudes; ++amplitude)
        for (uint32_t batch = 0; batch < batch_size; ++batch)
            packed[static_cast<std::size_t>(amplitude) * batch_size + batch] =
                states[batch][amplitude];
    return packed;
}

inline double max_batch_error(const state_t& packed, const qft_batch_t& expected) {
    const uint32_t batch_size = static_cast<uint32_t>(expected.size());
    double error = 0.0;
    for (uint32_t batch = 0; batch < batch_size; ++batch)
        for (uint32_t amplitude = 0; amplitude < expected[batch].size(); ++amplitude) {
            const complex_t& actual = packed[static_cast<std::size_t>(amplitude) *
                                             batch_size + batch];
            const complex_t& reference = expected[batch][amplitude];
            error = std::max(error, static_cast<double>(
                std::abs(actual.real - reference.real)));
            error = std::max(error, static_cast<double>(
                std::abs(actual.imag - reference.imag)));
        }
    return error;
}

inline double max_batch_norm_error(const state_t& packed, uint32_t batch_size) {
    double maximum = 0.0;
    const uint32_t amplitudes = static_cast<uint32_t>(packed.size() / batch_size);
    for (uint32_t batch = 0; batch < batch_size; ++batch) {
        double norm = 0.0;
        for (uint32_t amplitude = 0; amplitude < amplitudes; ++amplitude) {
            const complex_t& value = packed[static_cast<std::size_t>(amplitude) *
                                            batch_size + batch];
            norm += static_cast<double>(value.real) * value.real +
                    static_cast<double>(value.imag) * value.imag;
        }
        maximum = std::max(maximum, std::abs(norm - 1.0));
    }
    return maximum;
}

#endif
