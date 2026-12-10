#include "sim.h"
#include "../../../shared/qasm_loader.h"

#include <chrono>
#include <cstdint>
#include <iomanip>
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
    if (ideal.size() != actual.size() || ideal.empty())
        throw std::invalid_argument("statevectors must have the same nonzero length");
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
    benchmark_result result{
        std::vector<std::uint64_t>(std::size_t{1} << qubits, 0), {}, 0.0};
    const auto start = std::chrono::high_resolution_clock::now();
    auto sim_results = sim.run_ideal(shots, gates);
    const auto end = std::chrono::high_resolution_clock::now();
    result.elapsed_time_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    result.states.reserve(sim_results.size());
    for (auto& shot : sim_results) {
        ++result.state_frequencies.at(shot.state_index);
        result.states.push_back(std::move(shot.final_state));
    }
    return result;
}

int main(int argc, char** argv) {
    std::uint64_t shots = 1;
    std::string qasm_path = "shared/qft_n10.qasm";
    std::mt19937 rng = [] {
        std::random_device rd;
        std::seed_seq seq{rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd()};
        return std::mt19937(seq);
    }();
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.rfind("--shots=", 0) == 0)
            shots = std::stoull(arg.substr(8));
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
    auto result = benchmark_ideal(sim, shots, qubits, gates);
    std::cout << "ideal elapsed time: " << result.elapsed_time_ns << "ns\n";
    if (sim.device_clock_mhz() == 0)
        throw std::runtime_error("Vortex reported a zero device clock");
    std::cout << "ideal device cycles: " << sim.last_device_cycles() << '\n';
    std::cout << "ideal modeled device time: "
              << (static_cast<double>(sim.last_device_cycles()) * 1000.0 /
                  sim.device_clock_mhz()) << "ns\n";
    std::cout << "ideal state fidelity: "
              << fidelity(reference_state, result.states.front()) << '\n';
    std::cout << "ideal frequencies" << '\n';
    for (const auto count : result.state_frequencies)
        std::cout << count << ' ';
    std::cout << '\n';
}
