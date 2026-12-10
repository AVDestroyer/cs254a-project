#include "sim.h"
#include "noise.h"
#include <iterator>
#include <stdexcept>
#include <utility>

QftSimulator::QftSimulator(state_t initial_state, std::mt19937& rng)
    : starting_state(std::move(initial_state)), rng(rng) {}

namespace {

int sample_error(const Gate& gate, std::mt19937& rng) {
    if (dynamic_cast<const U1Gate*>(&gate) ||
        dynamic_cast<const U2Gate*>(&gate))
        return noise::sample_depolarizing_1q(noise::single_error_rate, rng);
    if (dynamic_cast<const CXGate*>(&gate))
        return noise::sample_depolarizing_2q(noise::two_error_rate, rng);
    throw std::runtime_error("unknown primitive gate in noisy simulation");
}

void apply_error(const Gate& gate, state_t& state, int code) {
    if (code == 0) return;
    if (dynamic_cast<const U1Gate*>(&gate) ||
        dynamic_cast<const U2Gate*>(&gate)) {
        noise::apply_depolarizing_1q(state, code, gate.qubits()[0]);
    } else if (dynamic_cast<const CXGate*>(&gate)) {
        noise::apply_depolarizing_2q(state, code,
                                     gate.qubits()[0], gate.qubits()[1]);
    } else {
        throw std::runtime_error("unknown primitive gate in noisy simulation");
    }
}

void apply_noisy(const Gate& gate, state_t& state, std::mt19937& rng,
                 std::vector<int>& sampled_errors) {
    if (const auto* fused = dynamic_cast<const UnitaryGate*>(&gate)) {
        const auto& components = fused->components();
        if (components.empty())
            throw std::runtime_error("fused gate has no primitive noise sites");
        sampled_errors.clear();
        bool has_error = false;
        for (const auto& component : components) {
            const int code = sample_error(*component, rng);
            sampled_errors.push_back(code);
            has_error |= code != 0;
        }
        if (!has_error) {
            fused->apply(state);
            return;
        }
        for (std::size_t i = 0; i < components.size(); ++i) {
            components[i]->apply(state);
            apply_error(*components[i], state, sampled_errors[i]);
        }
        return;
    }
    gate.apply(state);
    apply_error(gate, state, sample_error(gate, rng));
}

std::vector<cpu_sim_stats> simulate_recursive(
    const std::vector<SubcircuitConfig>& subcircuits,
    const gate_list_t& gates,
    const std::vector<FusionResult>* fused_subcircuits,
    const state_t& running_state,
    std::uint64_t depth, std::uint64_t gate_start_idx, std::mt19937& rng) {
    std::vector<cpu_sim_stats> results;
    std::vector<int> sampled_errors;
    for (std::uint64_t branch = 0; branch < subcircuits[depth].shot_count;
         ++branch) {
        state_t working_state = running_state;
        if (fused_subcircuits) {
            for (const auto& gate : (*fused_subcircuits)[depth].gates)
                apply_noisy(*gate, working_state, rng, sampled_errors);
        } else {
            for (std::uint64_t i = gate_start_idx;
                 i < gate_start_idx + subcircuits[depth].gate_count; ++i)
                apply_noisy(*gates[i], working_state, rng, sampled_errors);
        }
        if (depth == subcircuits.size() - 1) {
            const auto outcome = sample_state(working_state, rng);
            results.push_back({outcome, std::move(working_state)});
        } else {
            auto descendants = simulate_recursive(
                subcircuits, gates, fused_subcircuits, working_state, depth + 1,
                gate_start_idx + subcircuits[depth].gate_count, rng);
            results.insert(results.end(),
                           std::make_move_iterator(descendants.begin()),
                           std::make_move_iterator(descendants.end()));
        }
    }
    return results;
}

} // namespace

std::vector<cpu_sim_stats> QftSimulator::run_ideal(
    std::uint64_t shots, const gate_list_t& gates) {
    std::vector<cpu_sim_stats> results;
    results.reserve(shots);
    for (std::uint64_t shot = 0; shot < shots; ++shot) {
        state_t state = starting_state;
        for (const auto& gate : gates) gate->apply(state);
        const auto outcome = sample_state(state, rng);
        results.push_back({outcome, std::move(state)});
    }
    return results;
}

std::vector<cpu_sim_stats> QftSimulator::run_noisy(
    std::uint64_t shots, const gate_list_t& gates) {
    std::vector<cpu_sim_stats> results;
    results.reserve(shots);
    std::vector<int> sampled_errors;
    for (std::uint64_t shot = 0; shot < shots; ++shot) {
        state_t state = starting_state;
        for (const auto& gate : gates)
            apply_noisy(*gate, state, rng, sampled_errors);
        const auto outcome = sample_state(state, rng);
        results.push_back({outcome, std::move(state)});
    }
    return results;
}

std::vector<cpu_sim_stats> QftSimulator::run_noisy_tqsim(
    const std::vector<SubcircuitConfig>& subcircuits,
    const gate_list_t& gates) {
    if (subcircuits.empty()) return {};
    return simulate_recursive(subcircuits, gates, nullptr,
                              starting_state, 0, 0, rng);
}

std::vector<cpu_sim_stats> QftSimulator::run_noisy_tqsim_fused(
    const std::vector<SubcircuitConfig>& subcircuits,
    const gate_list_t& gates,
    const std::vector<FusionResult>& fused_subcircuits) {
    if (subcircuits.size() != fused_subcircuits.size())
        throw std::invalid_argument("fused TQSim subcircuit count mismatch");
    if (subcircuits.empty()) return {};
    return simulate_recursive(subcircuits, gates, &fused_subcircuits,
                              starting_state, 0, 0, rng);
}
