#ifndef QUANTUM_SIMULATOR_NOISE_H
#define QUANTUM_SIMULATOR_NOISE_H

#include "benchmark.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <map>
#include <stdexcept>
#include <string>

// Pauli IDs: I=0, X=1, Y=2, Z=3. A depolarizing site chooses I with
// probability 1-p, otherwise one of all 4^k Pauli products uniformly.
struct pauli_error_t {
    uint32_t first_qubit = 0;
    uint32_t second_qubit = 0;
    uint32_t first_pauli = 0;
    uint32_t second_pauli = 0;
    bool active() const { return first_pauli != 0u || second_pauli != 0u; }
};

struct noise_config_t {
    double p1 = 0.0;
    double p2 = 0.0;
    uint32_t shots = 1;
    uint64_t seed = 0x254a2026u;
    bool requested = false;
};

inline double parse_probability(const std::string& value) {
    std::size_t end = 0;
    const double result = std::stod(value, &end);
    if (end != value.size() || !std::isfinite(result) || result < 0.0 || result > 1.0)
        throw std::invalid_argument("noise probability must be in [0, 1]");
    return result;
}

inline bool parse_noise_option(const std::string& option, noise_config_t& noise) {
    if (option.rfind("--noise1=", 0) == 0) {
        noise.p1 = parse_probability(option.substr(9));
    } else if (option.rfind("--noise2=", 0) == 0) {
        noise.p2 = parse_probability(option.substr(9));
    } else if (option.rfind("--shots=", 0) == 0) {
        noise.shots = parse_uint32(option.substr(8));
        if (noise.shots == 0u) throw std::invalid_argument("shots must be positive");
    } else if (option.rfind("--seed=", 0) == 0) {
        const std::string value = option.substr(7);
        if (value.empty() || value[0] == '-') throw std::invalid_argument("invalid seed");
        std::size_t end = 0;
        noise.seed = std::stoull(value, &end);
        if (end != value.size()) throw std::invalid_argument("invalid seed");
    } else {
        return false;
    }
    noise.requested = true;
    return true;
}

inline uint64_t noise_mix(uint64_t x) {
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30u)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27u)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31u);
}

inline uint64_t noise_random(uint64_t seed, uint32_t shot, uint64_t site, uint64_t stream) {
    return noise_mix(seed ^
                     noise_mix(static_cast<uint64_t>(shot) ^ 0xa0761d6478bd642full) ^
                     noise_mix(site ^ 0xe7037ed1a0b428dbull) ^
                     noise_mix(stream ^ 0x8ebc6af09c88c6e3ull));
}

inline double noise_uniform(uint64_t bits) {
    return static_cast<double>(bits >> 11u) * 0x1.0p-53;
}

inline pauli_error_t sample_pauli(const noise_config_t& noise, uint32_t shot,
                                   uint64_t site, uint32_t first, uint32_t second,
                                   bool two_qubit) {
    pauli_error_t error{first, second, 0, 0};
    const double p = two_qubit ? noise.p2 : noise.p1;
    if (p == 0.0 || noise_uniform(noise_random(noise.seed, shot, site, 0)) >= p)
        return error;
    const uint64_t choice = noise_random(noise.seed, shot, site, 1);
    error.first_pauli = static_cast<uint32_t>(choice & 3u);
    if (two_qubit) error.second_pauli = static_cast<uint32_t>((choice >> 2u) & 3u);
    return error;
}

// For each output basis index, read its unique source index. The phase is
// computed from source bits, including Y|0> = i|1> and Y|1> = -i|0>.
inline complex_t pauli_output(const complex_t& input, uint32_t source,
                              const pauli_error_t& error) {
    int phase = 0; // powers of i modulo four
    const uint32_t paulis[2] = {error.first_pauli, error.second_pauli};
    const uint32_t qubits[2] = {error.first_qubit, error.second_qubit};
    for (uint32_t item = 0; item < 2u; ++item) {
        const uint32_t bit = (source >> qubits[item]) & 1u;
        if (paulis[item] == 2u) phase += bit ? 3 : 1;
        if (paulis[item] == 3u && bit) phase += 2;
    }
    switch (phase & 3) {
    case 0: return input;
    case 1: return {-input.imag, input.real};
    case 2: return {-input.real, -input.imag};
    default: return {input.imag, -input.real};
    }
}

inline void apply_pauli_cpu(state_t& state, const pauli_error_t& error) {
    if (!error.active()) return;
    const uint32_t flip = ((error.first_pauli == 1u || error.first_pauli == 2u)
                           ? (1u << error.first_qubit) : 0u) |
                          ((error.second_pauli == 1u || error.second_pauli == 2u)
                           ? (1u << error.second_qubit) : 0u);
    state_t next(state.size());
    for (uint32_t output = 0; output < state.size(); ++output) {
        const uint32_t source = output ^ flip;
        next[output] = pauli_output(state[source], source, error);
    }
    state.swap(next);
}

inline uint32_t sample_measurement(const state_t& state, uint64_t seed, uint32_t shot) {
    const double threshold = noise_uniform(noise_random(seed, shot, UINT64_MAX, 2)) *
                             state_norm(state);
    double sum = 0.0;
    for (uint32_t index = 0; index < state.size(); ++index) {
        sum += static_cast<double>(state[index].real) * state[index].real +
               static_cast<double>(state[index].imag) * state[index].imag;
        if (sum > threshold) return index;
    }
    return static_cast<uint32_t>(state.size() - 1u);
}

struct noise_report_t {
    uint32_t shots = 0;
    uint64_t sites = 0;
    uint64_t noise_launches = 0;
    uint64_t total_launches = 0;
    uint64_t cycles = 0;
    uint64_t clock_mhz = 0;
    double cpu_ms = 0.0;
    double max_error = 0.0;
    double max_norm_error = 0.0;
    double ensemble_tvd = 0.0;
    uint64_t fused_stages = 0;
    uint64_t fallback_stages = 0;
    uint64_t lookup_bytes = 0;
    double host_setup_ms = 0.0;
    std::map<uint32_t, uint32_t> counts;
};

inline double probability_tvd(const state_t& first, const state_t& second) {
    double sum = 0.0;
    for (std::size_t index = 0; index < first.size(); ++index) {
        const double p = static_cast<double>(first[index].real) * first[index].real +
                         static_cast<double>(first[index].imag) * first[index].imag;
        const double q = static_cast<double>(second[index].real) * second[index].real +
                         static_cast<double>(second[index].imag) * second[index].imag;
        sum += std::abs(p - q);
    }
    return 0.5 * sum;
}

inline void print_noise_report(const char* algorithm, const char* site_model,
                               const noise_config_t& config,
                               const noise_report_t& report, bool passed) {
    const double modeled_ms = static_cast<double>(report.cycles) /
                              (static_cast<double>(report.clock_mhz) * 1000.0);
    std::cout << std::fixed << std::setprecision(9)
              << "Noise model: " << site_model << "; depolarizing p1=" << config.p1
              << ", p2=" << config.p2 << ", seed=" << config.seed << '\n'
              << "Shots: " << report.shots << ", noise sites: " << report.sites
              << ", noise launches: " << report.noise_launches << '\n'
              << "CPU trajectory execution time: " << report.cpu_ms << " ms\n"
              << "Total modeled device time: " << modeled_ms << " ms\n"
              << "Maximum trajectory amplitude error: " << report.max_error << '\n'
              << "Maximum norm error: " << report.max_norm_error << '\n'
              << "Fused stages: " << report.fused_stages
              << ", fallback stages: " << report.fallback_stages << '\n'
              << "Lookup table bytes uploaded: " << report.lookup_bytes
              << ", host setup time: " << report.host_setup_ms << " ms\n"
              << "Mean trajectory output-distribution TVD: "
              << report.ensemble_tvd / report.shots << '\n'
              << "NOISE_JSON: {\"algorithm\":\"" << algorithm
              << "\",\"site_model\":\"" << site_model
              << "\",\"shots\":" << report.shots
              << ",\"p1\":" << config.p1 << ",\"p2\":" << config.p2
              << ",\"seed\":" << config.seed
              << ",\"sites\":" << report.sites
              << ",\"noise_launches\":" << report.noise_launches
              << ",\"total_launches\":" << report.total_launches
              << ",\"cpu_ms\":" << report.cpu_ms
              << ",\"device_cycles\":" << report.cycles
              << ",\"clock_mhz\":" << report.clock_mhz
              << ",\"modeled_device_ms\":" << modeled_ms
              << ",\"max_error\":" << report.max_error
              << ",\"max_norm_error\":" << report.max_norm_error
              << ",\"mean_trajectory_tvd\":" << report.ensemble_tvd / report.shots
              << ",\"fused_stages\":" << report.fused_stages
              << ",\"fallback_stages\":" << report.fallback_stages
              << ",\"lookup_bytes\":" << report.lookup_bytes
              << ",\"host_setup_ms\":" << report.host_setup_ms
              << ",\"measurement_counts\":{";
    bool first = true;
    for (const auto& item : report.counts) {
        if (!first) std::cout << ',';
        std::cout << '"' << item.first << "\":" << item.second;
        first = false;
    }
    std::cout << "},\"passed\":" << (passed ? "true" : "false") << "}\n"
              << (passed ? "PASSED\n" : "FAILED\n");
}

#endif
