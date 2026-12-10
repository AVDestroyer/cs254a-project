#include "sim.h"
#include "../../../shared/fusion.h"
#include "../../../shared/qasm_loader.h"
#include "../../../tqsim/subcircuit.h"
#include "noise.h"
#include <iostream>
#include <iomanip>
#include <random>
#include <chrono>
#include <stdexcept>
#include <string>
#include <utility>

std::uint32_t qubit_count = 0;
constexpr std::size_t fusion_width = 3;

struct benchmark_result
{
    std::vector<uint64_t> state_frequencies;
    std::vector<state_t> states;
    double elapsed_time_ns;
};

// state_t gen_start_states(uint64_t qubits, uint32_t seed = 0x254a2026u) {
//     state_t state(1u << qubits);
//     std::mt19937 engine(seed);
//     std::uniform_int_distribution<int> value(-1000, 1000);
//     double norm = 0.0;
//     for (complex_t& amplitude : state) {
//         amplitude.real = static_cast<float>(value(engine));
//         amplitude.imag = static_cast<float>(value(engine));
//         norm += static_cast<double>(amplitude.real) * amplitude.real +
//                 static_cast<double>(amplitude.imag) * amplitude.imag;
//     }
//     const float scale = static_cast<float>(1.0 / std::sqrt(norm));
//     for (complex_t& amplitude : state) {
//         amplitude.real *= scale;
//         amplitude.imag *= scale;
//     }
//     return state;
// }

state_t gen_all_zero_state(uint64_t qubits)
{
    state_t state(1u << qubits);
    state[0].real = 1;
    return state;
}

benchmark_result benchmark_ideal(QftSimulator sim, uint64_t shots,
                                 const gate_list_t& gates)
{
    benchmark_result result = {std::vector<uint64_t>(1 << qubit_count, 0), {}, 0.0};

    auto start = std::chrono::high_resolution_clock::now();
    std::vector<cpu_sim_stats> sim_results = sim.run_ideal(shots, gates);
    auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    for (auto &shot_stats : sim_results)
    {
        result.state_frequencies[shot_stats.state_index] += 1;
        result.states.push_back(std::move(shot_stats.final_state));
    }
    return result;
}

benchmark_result benchmark_ideal_fused(QftSimulator sim, uint64_t shots,
                                       const gate_list_t& gates)
{
    FusionResult fused = fuse_gates(gates, qubit_count, fusion_width);
    return benchmark_ideal(std::move(sim), shots, fused.gates);
}

benchmark_result benchmark_noisy(QftSimulator sim, uint64_t shots,
                                 const gate_list_t& gates)
{
    benchmark_result result = {std::vector<uint64_t>(1 << qubit_count, 0), {}, 0.0};

    auto start = std::chrono::high_resolution_clock::now();
    std::vector<cpu_sim_stats> sim_results = sim.run_noisy(shots, gates);
    auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    for (auto &shot_stats : sim_results)
    {
        result.state_frequencies[shot_stats.state_index] += 1;
        result.states.push_back(std::move(shot_stats.final_state));
    }
    return result;
}

benchmark_result benchmark_noisy_fused(QftSimulator sim, uint64_t shots,
                                       const gate_list_t& gates)
{
    FusionResult fused = fuse_gates(gates, qubit_count, fusion_width);
    return benchmark_noisy(std::move(sim), shots, fused.gates);
}

benchmark_result benchmark_noisy_tqsim(QftSimulator sim, uint64_t shots,
                                       const gate_list_t& gates)
{
    benchmark_result result = {std::vector<uint64_t>(1 << qubit_count, 0), {}, 0.0};

    std::vector<SubcircuitConfig> subcircuits = computeSubcircuits(gates, shots, noise::single_error_rate, noise::two_error_rate);
    auto start = std::chrono::high_resolution_clock::now();
    std::vector<cpu_sim_stats> sim_results = sim.run_noisy_tqsim(subcircuits, gates);
    auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    for (auto &shot_stats : sim_results)
    {
        result.state_frequencies[shot_stats.state_index] += 1;
        result.states.push_back(std::move(shot_stats.final_state));
    }
    return result;
}

benchmark_result benchmark_noisy_tqsim_fused(QftSimulator sim, uint64_t shots,
                                             const gate_list_t& gates)
{
    benchmark_result result = {std::vector<uint64_t>(1 << qubit_count, 0), {}, 0.0};
    std::vector<SubcircuitConfig> subcircuits = computeSubcircuits(
        gates, shots, noise::single_error_rate, noise::two_error_rate);
    std::vector<FusionResult> fused_subcircuits;
    fused_subcircuits.reserve(subcircuits.size());
    std::size_t first_gate = 0;
    for (const auto& subcircuit : subcircuits) {
        if (subcircuit.gate_count > gates.size() - first_gate)
            throw std::invalid_argument("TQSim partition exceeds circuit length");
        const std::size_t last_gate = first_gate + subcircuit.gate_count;
        fused_subcircuits.push_back(fuse_gates(
            gates, qubit_count, fusion_width, first_gate, last_gate));
        first_gate = last_gate;
    }
    if (first_gate != gates.size())
        throw std::invalid_argument("TQSim partition omits gates");

    auto start = std::chrono::high_resolution_clock::now();
    std::vector<cpu_sim_stats> sim_results = sim.run_noisy_tqsim_fused(
        subcircuits, gates, fused_subcircuits);
    auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    for (auto& shot_stats : sim_results) {
        result.state_frequencies[shot_stats.state_index] += 1;
        result.states.push_back(std::move(shot_stats.final_state));
    }
    return result;
}

double fidelity(const state_t& ideal, const state_t& nonideal)
{

    long double overlap_real = 0.0;
    long double overlap_imag = 0.0;
    long double ideal_norm = 0.0;
    long double nonideal_norm = 0.0;
    for (std::size_t i = 0; i < ideal.size(); ++i) {
        const auto& a = ideal[i];
        const auto& b = nonideal[i];
        overlap_real += a.real * b.real + a.imag * b.imag;
        overlap_imag += a.real * b.imag - a.imag * b.real;
        ideal_norm += a.real * a.real + a.imag * a.imag;
        nonideal_norm += b.real * b.real + b.imag * b.imag;
    }

    return static_cast<double>((overlap_real * overlap_real +
                                overlap_imag * overlap_imag) /
                               (ideal_norm * nonideal_norm));
}

int main(int argc, char** argv)
{
    uint64_t shots = 32'000;
    bool ideal_only = false;
    std::string qasm_path = "shared/qft_n10.qasm";

    std::mt19937 rng = []
    {
        std::random_device rd;
        std::seed_seq seq{rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd()};
        return std::mt19937(seq);
    }();
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--ideal-only")
            ideal_only = true;
        else if (arg.rfind("--qasm=", 0) == 0)
            qasm_path = arg.substr(7);
        else if (arg.rfind("--shots=", 0) == 0)
            shots = std::stoull(arg.substr(8));
        else if (arg.rfind("--seed=", 0) == 0)
            rng.seed(static_cast<std::mt19937::result_type>(
                std::stoul(arg.substr(7))));
        else
            throw std::invalid_argument("unknown option: " + arg);
    }
    if (shots == 0)
        throw std::invalid_argument("shots must be positive");

    QasmCircuit circuit = load_qasm(qasm_path);
    qubit_count = circuit.qubits;
    gate_list_t gates = std::move(circuit.gates);

    std::cout << "circuit path: " << qasm_path << '\n';
    std::cout << "circuit qubits: " << qubit_count << '\n';
    std::cout << "gate count: " << gates.size() << '\n';
    std::cout << "shots: " << shots << '\n';
    std::mt19937 ideal_fused_rng = rng;

    state_t reference_state = gen_all_zero_state(qubit_count);
    for (const auto& gate : gates)
        gate->apply(reference_state);

    benchmark_result ideal_results = benchmark_ideal(QftSimulator(gen_all_zero_state(qubit_count), rng), shots, gates);
    std::cout << "ideal elapsed time: " << ideal_results.elapsed_time_ns << "ns" << std::endl;
    state_t ideal_final_state = std::move(ideal_results.states.front());
    ideal_results.states.clear();
    std::cout << std::setprecision(12);
    std::cout << "ideal state fidelity: "
              << fidelity(reference_state, ideal_final_state) << '\n';

    if (ideal_only) {
        std::cout << "ideal frequencies" << '\n';
        for (const auto count : ideal_results.state_frequencies)
            std::cout << count << ' ';
        std::cout << '\n';
        return 0;
    }

    benchmark_result ideal_fused_results = benchmark_ideal_fused(QftSimulator(gen_all_zero_state(qubit_count), ideal_fused_rng), shots, gates);
    std::cout << "ideal_fused elapsed time: " << ideal_fused_results.elapsed_time_ns << "ns" << std::endl;
    ideal_fused_results.states.clear();

    std::mt19937 noisy_fused_rng = rng;
    benchmark_result noisy_results = benchmark_noisy(QftSimulator(gen_all_zero_state(qubit_count), rng), shots, gates);
    std::cout << "noisy elapsed time: " << noisy_results.elapsed_time_ns << "ns" << std::endl;
    long double noisy_fidelity_sum = 0.0;
    for (const state_t& state : noisy_results.states)
    {
        noisy_fidelity_sum += fidelity(ideal_final_state, state);
    }
    const long double noisy_average_fidelity = noisy_fidelity_sum / noisy_results.states.size();
    noisy_results.states.clear();

    benchmark_result noisy_fused_results = benchmark_noisy_fused(QftSimulator(gen_all_zero_state(qubit_count), noisy_fused_rng), shots, gates);
    std::cout << "noisy_fused elapsed time: " << noisy_fused_results.elapsed_time_ns << "ns" << std::endl;
    long double noisy_fused_fidelity_sum = 0.0;
    for (const state_t& state : noisy_fused_results.states)
        noisy_fused_fidelity_sum += fidelity(ideal_final_state, state);
    const long double noisy_fused_average_fidelity =
        noisy_fused_fidelity_sum / noisy_fused_results.states.size();
    noisy_fused_results.states.clear();

    std::mt19937 tqsim_fused_rng = rng;
    benchmark_result noisy_tqsim_results = benchmark_noisy_tqsim(QftSimulator(gen_all_zero_state(qubit_count), rng), shots, gates);
    std::cout << "tqsim noisy elapsed time: " << noisy_tqsim_results.elapsed_time_ns << "ns" << std::endl;
    long double tqsim_fidelity_sum = 0.0;
    for (const state_t& state : noisy_tqsim_results.states)
    {
        tqsim_fidelity_sum += fidelity(ideal_final_state, state);
    }
    const long double tqsim_average_fidelity = tqsim_fidelity_sum / noisy_tqsim_results.states.size();
    noisy_tqsim_results.states.clear();

    benchmark_result noisy_tqsim_fused_results = benchmark_noisy_tqsim_fused(
        QftSimulator(gen_all_zero_state(qubit_count), tqsim_fused_rng), shots, gates);
    std::cout << "tqsim noisy_fused elapsed time: "
              << noisy_tqsim_fused_results.elapsed_time_ns << "ns" << std::endl;
    long double tqsim_fused_fidelity_sum = 0.0;
    for (const state_t& state : noisy_tqsim_fused_results.states)
        tqsim_fused_fidelity_sum += fidelity(ideal_final_state, state);
    const long double tqsim_fused_average_fidelity =
        tqsim_fused_fidelity_sum / noisy_tqsim_fused_results.states.size();
    noisy_tqsim_fused_results.states.clear();

    std::cout << "noisy average fidelity: "
              << noisy_average_fidelity << std::endl;
    std::cout << "noisy_fused average fidelity: "
              << noisy_fused_average_fidelity << std::endl;
    std::cout << "tqsim noisy average fidelity: "
              << tqsim_average_fidelity << std::endl;
    std::cout << "tqsim noisy_fused average fidelity: "
              << tqsim_fused_average_fidelity << std::endl;

    std::cout << "ideal frequencies" << std::endl;
    for (const auto &freq : ideal_results.state_frequencies)
    {
        std::cout << freq << " ";
    }
    std::cout << std::endl;

    std::cout << "ideal_fused frequencies" << std::endl;
    for (const auto &freq : ideal_fused_results.state_frequencies)
    {
        std::cout << freq << " ";
    }
    std::cout << std::endl;


    std::cout << "noisy frequencies:" << std::endl;
    for (const auto &freq : noisy_results.state_frequencies)
    {
        std::cout << freq << " ";
    }
    std::cout << std::endl;

    std::cout << "noisy_fused frequencies:" << std::endl;
    for (const auto &freq : noisy_fused_results.state_frequencies)
    {
        std::cout << freq << " ";
    }
    std::cout << std::endl;

    std::cout << "tqsim noisy frequencies:" << std::endl;
    for (const auto &freq : noisy_tqsim_results.state_frequencies)
    {
        std::cout << freq << " ";
    }
    std::cout << std::endl;

    std::cout << "tqsim noisy_fused frequencies:" << std::endl;
    for (const auto& freq : noisy_tqsim_fused_results.state_frequencies)
        std::cout << freq << " ";
    std::cout << std::endl;
    return 0;
}
