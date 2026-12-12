#include "sim.h"
#include "../../../shared/qasm_loader.h"
#include "../../../shared/fusion.h"
#include "../cpu/noise.h"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct benchmark_result {
    std::vector<std::uint64_t> state_frequencies;
    std::vector<state_t> states;
    double elapsed_time_ns;
};

state_t gen_all_zero_state(std::uint32_t qubits) {
    state_t state(std::size_t{1} << qubits, {0.0, 0.0});
    state[0].real = 1.0;
    return state;
}

double fidelity(const state_t& ideal, const state_t& actual) {
    long double overlap_real = 0.0;
    long double overlap_imag = 0.0;
    long double ideal_norm = 0.0;
    long double actual_norm = 0.0;
    for (std::size_t i = 0; i < ideal.size(); ++i) {
        const auto& a = ideal[i];
        const auto& b = actual[i];
        overlap_real += a.real * b.real + a.imag * b.imag;
        overlap_imag += a.real * b.imag - a.imag * b.real;
        ideal_norm += a.real * a.real + a.imag * a.imag;
        actual_norm += b.real * b.real + b.imag * b.imag;
    }
    return static_cast<double>(
        (overlap_real * overlap_real + overlap_imag * overlap_imag) /
        (ideal_norm * actual_norm));
}

benchmark_result benchmark_ideal(QftSimulator& sim, std::uint64_t shots,
                                 std::uint32_t qubits, const gate_list_t& gates) {
    benchmark_result result = {
        std::vector<std::uint64_t>(std::size_t{1} << qubits, 0), {}, 0.0};
    const auto start = std::chrono::high_resolution_clock::now();
    auto sim_results = sim.run_ideal(shots, gates);
    const auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    for (auto& shot : sim_results) {
        ++result.state_frequencies[shot.state_index];
        result.states.push_back(std::move(shot.final_state));
    }
    return result;
}

benchmark_result benchmark_noisy(QftSimulator& sim, std::uint64_t shots,
                                 std::uint32_t qubits, const gate_list_t& gates) {
    benchmark_result result = {
        std::vector<std::uint64_t>(std::size_t{1} << qubits, 0), {}, 0.0};
    const auto start = std::chrono::high_resolution_clock::now();
    auto sim_results = sim.run_noisy(shots, gates);
    const auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    for (auto& shot : sim_results) {
        ++result.state_frequencies[shot.state_index];
        result.states.push_back(std::move(shot.final_state));
    }
    return result;
}

benchmark_result benchmark_noisy_tqsim(QftSimulator& sim, std::uint64_t shots,
                                       std::uint32_t qubits,
                                       const gate_list_t& gates) {
    benchmark_result result = {
        std::vector<std::uint64_t>(std::size_t{1} << qubits, 0), {}, 0.0};
    const auto subcircuits = computeSubcircuits(
        gates, shots, noise::single_error_rate, noise::two_error_rate);
    const auto start = std::chrono::high_resolution_clock::now();
    auto sim_results = sim.run_noisy_tqsim(subcircuits, gates);
    const auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    for (auto& shot : sim_results) {
        ++result.state_frequencies[shot.state_index];
        result.states.push_back(std::move(shot.final_state));
    }
    return result;
}

benchmark_result benchmark_noisy_tqsim_fused(
    QftSimulator& sim, std::uint64_t shots, std::uint32_t qubits,
    const gate_list_t& gates, std::size_t fusion_width) {
    benchmark_result result = {
        std::vector<std::uint64_t>(std::size_t{1} << qubits, 0), {}, 0.0};
    const auto subcircuits = computeSubcircuits(
        gates, shots, noise::single_error_rate, noise::two_error_rate);
    std::vector<FusionResult> fused_subcircuits;
    fused_subcircuits.reserve(subcircuits.size());
    std::size_t first_gate = 0;
    for (const auto& subcircuit : subcircuits) {
        const std::size_t last_gate = first_gate + subcircuit.gate_count;
        fused_subcircuits.push_back(fuse_gates(
            gates, qubits, fusion_width, first_gate, last_gate));
        first_gate = last_gate;
    }
    const auto start = std::chrono::high_resolution_clock::now();
    auto sim_results = sim.run_noisy_tqsim_fused(
        subcircuits, gates, fused_subcircuits);
    const auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    for (auto& shot : sim_results) {
        ++result.state_frequencies[shot.state_index];
        result.states.push_back(std::move(shot.final_state));
    }
    return result;
}

int main(int argc, char** argv) {
    std::uint64_t shots = 1;
    std::size_t fusion_width = 3;
    bool run_noise = false;
    std::string qasm_path = "circuits/qft_n10.qasm";
    std::mt19937 rng = [] {
        std::random_device rd;
        std::seed_seq seq{rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd()};
        return std::mt19937(seq);
    }();
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.rfind("--shots=", 0) == 0)
            shots = std::stoull(arg.substr(8));
        else if (arg.rfind("--fusion-width=", 0) == 0)
            fusion_width = std::stoull(arg.substr(15));
        else if (arg == "--noise")
            run_noise = true;
        else if (arg.rfind("--qasm=", 0) == 0)
            qasm_path = arg.substr(7);
        else if (arg.rfind("--seed=", 0) == 0)
            rng.seed(static_cast<std::mt19937::result_type>(
                std::stoul(arg.substr(7))));
        else
            throw std::invalid_argument("unknown option: " + arg);
    }
    if (shots == 0)
        throw std::invalid_argument("shots must be positive");

    QasmCircuit circuit = load_qasm(qasm_path);
    const auto qubits = circuit.qubits;
    const auto& gates = circuit.gates;
    state_t reference_state = gen_all_zero_state(qubits);
    for (const auto& gate : gates)
        gate->apply(reference_state);

    std::cout << "circuit path: " << qasm_path << '\n';
    std::cout << "circuit qubits: " << qubits << '\n';
    std::cout << "gate count: " << gates.size() << '\n';
    std::cout << "shots: " << shots << '\n';

    QftSimulator sim(gen_all_zero_state(qubits), rng);
    if (sim.device_clock_mhz() == 0)
        throw std::runtime_error("Vortex reported a zero device clock");
    const double ns_per_cycle = 1000.0 / sim.device_clock_mhz();

    FusionResult fused = fuse_gates(gates, qubits, fusion_width);
    std::mt19937 ideal_fused_rng = rng;
    benchmark_result ideal = benchmark_ideal(sim, shots, qubits, gates);
    std::cout << "ideal elapsed time: " << ideal.elapsed_time_ns << "ns\n";
    std::cout << "ideal device cycles: " << sim.last_device_cycles() << '\n';
    std::cout << "ideal modeled device time: "
              << sim.last_device_cycles() * ns_per_cycle << "ns\n";
    std::cout << "ideal state fidelity: "
              << fidelity(reference_state, ideal.states.front()) << '\n';
    std::cout << "ideal frequencies" << '\n';
    for (const auto count : ideal.state_frequencies)
        std::cout << count << ' ';
    std::cout << '\n';

    std::mt19937 after_ideal_rng = rng;
    rng = ideal_fused_rng;
    benchmark_result ideal_fused = benchmark_ideal(sim, shots, qubits, fused.gates);
    rng = after_ideal_rng;
    std::cout << "ideal_fused elapsed time: " << ideal_fused.elapsed_time_ns << "ns\n";
    std::cout << "ideal_fused device cycles: " << sim.last_device_cycles() << '\n';
    std::cout << "ideal_fused modeled device time: "
              << sim.last_device_cycles() * ns_per_cycle << "ns\n";
    std::cout << "ideal_fused state fidelity: "
              << fidelity(reference_state, ideal_fused.states.front()) << '\n';
    std::cout << "ideal_fused frequencies" << '\n';
    for (const auto count : ideal_fused.state_frequencies)
        std::cout << count << ' ';
    std::cout << '\n';

    if (!run_noise) return 0;

    std::mt19937 noisy_fused_rng = rng;
    benchmark_result noisy = benchmark_noisy(sim, shots, qubits, gates);
    std::cout << "noisy elapsed time: " << noisy.elapsed_time_ns << "ns\n";
    std::cout << "noisy device cycles: " << sim.last_device_cycles() << '\n';
    std::cout << "noisy modeled device time: "
              << sim.last_device_cycles() * ns_per_cycle << "ns\n";
    long double noisy_fidelity_sum = 0.0;
    for (const auto& state : noisy.states)
        noisy_fidelity_sum += fidelity(reference_state, state);
    std::cout << "noisy average fidelity: "
              << noisy_fidelity_sum / noisy.states.size() << '\n';
    std::cout << "noisy frequencies:" << '\n';
    for (const auto count : noisy.state_frequencies)
        std::cout << count << ' ';
    std::cout << '\n';

    std::mt19937 after_noisy_rng = rng;
    rng = noisy_fused_rng;
    benchmark_result noisy_fused = benchmark_noisy(sim, shots, qubits, fused.gates);
    rng = after_noisy_rng;
    std::cout << "noisy_fused elapsed time: " << noisy_fused.elapsed_time_ns << "ns\n";
    std::cout << "noisy_fused device cycles: " << sim.last_device_cycles() << '\n';
    std::cout << "noisy_fused modeled device time: "
              << sim.last_device_cycles() * ns_per_cycle << "ns\n";
    long double noisy_fused_fidelity_sum = 0.0;
    for (const auto& state : noisy_fused.states)
        noisy_fused_fidelity_sum += fidelity(reference_state, state);
    std::cout << "noisy_fused average fidelity: "
              << noisy_fused_fidelity_sum / noisy_fused.states.size() << '\n';
    std::cout << "noisy_fused frequencies:" << '\n';
    for (const auto count : noisy_fused.state_frequencies)
        std::cout << count << ' ';
    std::cout << '\n';

    std::mt19937 tqsim_fused_rng = rng;
    benchmark_result tqsim = benchmark_noisy_tqsim(sim, shots, qubits, gates);
    std::cout << "tqsim noisy elapsed time: " << tqsim.elapsed_time_ns << "ns\n";
    std::cout << "tqsim noisy device cycles: " << sim.last_device_cycles() << '\n';
    std::cout << "tqsim noisy modeled device time: "
              << sim.last_device_cycles() * ns_per_cycle << "ns\n";
    long double tqsim_fidelity_sum = 0.0;
    for (const auto& state : tqsim.states)
        tqsim_fidelity_sum += fidelity(reference_state, state);
    std::cout << "tqsim noisy average fidelity: "
              << tqsim_fidelity_sum / tqsim.states.size() << '\n';
    std::cout << "tqsim noisy frequencies:" << '\n';
    for (const auto count : tqsim.state_frequencies)
        std::cout << count << ' ';
    std::cout << '\n';

    rng = tqsim_fused_rng;
    benchmark_result tqsim_fused = benchmark_noisy_tqsim_fused(
        sim, shots, qubits, gates, fusion_width);
    std::cout << "tqsim noisy_fused elapsed time: "
              << tqsim_fused.elapsed_time_ns << "ns\n";
    std::cout << "tqsim noisy_fused device cycles: "
              << sim.last_device_cycles() << '\n';
    std::cout << "tqsim noisy_fused modeled device time: "
              << sim.last_device_cycles() * ns_per_cycle << "ns\n";
    long double tqsim_fused_fidelity_sum = 0.0;
    for (const auto& state : tqsim_fused.states)
        tqsim_fused_fidelity_sum += fidelity(reference_state, state);
    std::cout << "tqsim noisy_fused average fidelity: "
              << tqsim_fused_fidelity_sum / tqsim_fused.states.size() << '\n';
    std::cout << "tqsim noisy_fused frequencies:" << '\n';
    for (const auto count : tqsim_fused.state_frequencies)
        std::cout << count << ' ';
    std::cout << '\n';
}
