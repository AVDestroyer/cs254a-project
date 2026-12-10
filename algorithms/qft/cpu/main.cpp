#include "sim.h"
#include "../shared/gate_types.h"
#include "../shared/qasm_loader.h"
#include "../../../tqsim/subcircuit.h"
#include "noise.h"
#include <iostream>
#include <random>
#include <chrono>
#include <stdexcept>
#include <utility>

std::uint32_t qubit_count = 0;

struct benchmark_result
{
    std::vector<uint64_t> state_frequencies;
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
    benchmark_result result = {std::vector<uint64_t>(1 << qubit_count, 0), 0};

    auto start = std::chrono::high_resolution_clock::now();
    std::vector<cpu_sim_stats> sim_results = sim.run_ideal(shots, gates);
    auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    for (const auto &shot_stats : sim_results)
    {
        result.state_frequencies[shot_stats.state_index] += 1;
    }
    return result;
}

benchmark_result benchmark_noisy(QftSimulator sim, uint64_t shots,
                                 const gate_list_t& gates)
{
    benchmark_result result = {std::vector<uint64_t>(1 << qubit_count, 0), 0};

    auto start = std::chrono::high_resolution_clock::now();
    std::vector<cpu_sim_stats> sim_results = sim.run_noisy(shots, gates);
    auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    for (const auto &shot_stats : sim_results)
    {
        result.state_frequencies[shot_stats.state_index] += 1;
    }
    return result;
}

benchmark_result benchmark_noisy_tqsim(QftSimulator sim, uint64_t shots,
                                       const gate_list_t& gates)
{
    benchmark_result result = {std::vector<uint64_t>(1 << qubit_count, 0), 0};

    auto start = std::chrono::high_resolution_clock::now();
    std::vector<SubcircuitConfig> subcircuits = computeSubcircuits(gates, shots, noise::single_error_rate, noise::two_error_rate);
    std::vector<cpu_sim_stats> sim_results = sim.run_noisy_tqsim(subcircuits, gates);
    auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    for (const auto &shot_stats : sim_results)
    {
        result.state_frequencies[shot_stats.state_index] += 1;
    }
    return result;
}

int main()
{
    QasmCircuit circuit = load_qasm("algorithms/qft/shared/qft_n10.qasm");
    qubit_count = circuit.qubits;
    gate_list_t gates = std::move(circuit.gates);
    QasmCircuit fused = load_qasm(
        "algorithms/qft/shared/qft_n10_fused_k3.qasm");
    if (fused.qubits != qubit_count)
        throw std::invalid_argument("fused circuit has a different qubit count");
    for (const auto& gate : fused.gates) {
        if (!dynamic_cast<const UnitaryGate*>(gate.get()))
            throw std::invalid_argument("fused circuit contains an unfused call");
    }
    gate_list_t fused_gates = std::move(fused.gates);

    uint64_t shots = 32'000;
    std::mt19937 rng = []
    {
        std::random_device rd;
        std::seed_seq seq{rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd()};
        return std::mt19937(seq);
    }();
    std::mt19937 ideal_fused_rng = rng;

    benchmark_result ideal_results = benchmark_ideal(QftSimulator(gen_all_zero_state(qubit_count), rng), shots, gates);
    std::cout << "ideal elapsed time: " << ideal_results.elapsed_time_ns << "ns" << std::endl;

    benchmark_result ideal_fused_results = benchmark_ideal(QftSimulator(gen_all_zero_state(qubit_count), ideal_fused_rng), shots, fused_gates);
    std::cout << "ideal_fused elapsed time: " << ideal_fused_results.elapsed_time_ns << "ns" << std::endl;

    std::mt19937 noisy_fused_rng = rng;
    benchmark_result noisy_results = benchmark_noisy(QftSimulator(gen_all_zero_state(qubit_count), rng), shots, gates);
    std::cout << "noisy elapsed time: " << noisy_results.elapsed_time_ns << "ns" << std::endl;

    benchmark_result noisy_fused_results = benchmark_noisy(QftSimulator(gen_all_zero_state(qubit_count), noisy_fused_rng), shots, fused_gates);
    std::cout << "noisy_fused elapsed time: " << noisy_fused_results.elapsed_time_ns << "ns" << std::endl;

    // Should be fine to reuse the same mersenne rng since the state has been advanced
    benchmark_result noisy_tqsim_results = benchmark_noisy_tqsim(QftSimulator(gen_all_zero_state(qubit_count), rng), shots, gates);
    std::cout << "tqsim noisy elapsed time: " << noisy_tqsim_results.elapsed_time_ns << "ns" << std::endl;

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
    return 0;
}
