#include "sim.h"
#include "../../../shared/gate_types.h"
#include "../../../tqsim/subcircuit.h"
#include "noise.h"
#include <iostream>
#include <random>
#include <chrono>
#include <utility>

uint64_t gate_count = 10;
/* Note that this is a benchmarking sequence of gates and it is meant to be run on an all-zero basis state */
// Currently for qft_n10.txt
std::vector<Gate> gates{
    {GateType::U2, {0.0, 3.141592653589793}, {0}},
    {GateType::U2, {0.0, 3.141592653589793}, {2}},
    {GateType::U2, {0.0, 3.141592653589793}, {4}},
    {GateType::U2, {0.0, 3.141592653589793}, {7}},
    {GateType::U2, {0.0, 3.141592653589793}, {8}},
    {GateType::U1, {0.7853981633974483}, {9}},
    {GateType::CX, {}, {9, 8}},
    {GateType::U1, {-0.7853981633974483}, {8}},
    {GateType::CX, {}, {9, 8}},
    {GateType::U2, {0.7853981633974483, -2.356194490192345}, {8}},
    {GateType::U1, {0.39269908169872414}, {9}},
    {GateType::CX, {}, {9, 7}},
    {GateType::U1, {-0.39269908169872414}, {7}},
    {GateType::CX, {}, {9, 7}},
    {GateType::U1, {0.39269908169872414}, {7}},
    {GateType::CX, {}, {8, 7}},
    {GateType::U1, {-0.7853981633974483}, {7}},
    {GateType::CX, {}, {8, 7}},
    {GateType::U2, {0.7853981633974483, -2.356194490192345}, {7}},
    {GateType::U1, {0.39269908169872414}, {8}},
    {GateType::U1, {0.19634954084936207}, {9}},
    {GateType::CX, {}, {9, 6}},
    {GateType::U1, {-0.19634954084936207}, {6}},
    {GateType::CX, {}, {9, 6}},
    {GateType::U1, {0.19634954084936207}, {6}},
    {GateType::CX, {}, {8, 6}},
    {GateType::U1, {-0.39269908169872414}, {6}},
    {GateType::CX, {}, {8, 6}},
    {GateType::U1, {0.39269908169872414}, {6}},
    {GateType::CX, {}, {7, 6}},
    {GateType::U1, {-0.7853981633974483}, {6}},
    {GateType::CX, {}, {7, 6}},
    {GateType::U2, {0.7853981633974483, -2.356194490192345}, {6}},
    {GateType::U1, {0.39269908169872414}, {7}},
    {GateType::U1, {0.19634954084936207}, {8}},
    {GateType::U1, {0.09817477042468103}, {9}},
    {GateType::CX, {}, {9, 5}},
    {GateType::U1, {-0.09817477042468103}, {5}},
    {GateType::CX, {}, {9, 5}},
    {GateType::U1, {0.09817477042468103}, {5}},
    {GateType::CX, {}, {8, 5}},
    {GateType::U1, {-0.19634954084936207}, {5}},
    {GateType::CX, {}, {8, 5}},
    {GateType::U1, {0.19634954084936207}, {5}},
    {GateType::CX, {}, {7, 5}},
    {GateType::U1, {-0.39269908169872414}, {5}},
    {GateType::CX, {}, {7, 5}},
    {GateType::U1, {0.39269908169872414}, {5}},
    {GateType::CX, {}, {6, 5}},
    {GateType::U1, {-0.7853981633974483}, {5}},
    {GateType::CX, {}, {6, 5}},
    {GateType::U2, {0.7853981633974483, -2.356194490192345}, {5}},
    {GateType::U1, {0.39269908169872414}, {6}},
    {GateType::U1, {0.19634954084936207}, {7}},
    {GateType::U1, {0.09817477042468103}, {8}},
    {GateType::U1, {0.04908738521234052}, {9}},
    {GateType::CX, {}, {9, 4}},
    {GateType::U1, {-0.04908738521234052}, {4}},
    {GateType::CX, {}, {9, 4}},
    {GateType::U1, {0.04908738521234052}, {4}},
    {GateType::CX, {}, {8, 4}},
    {GateType::U1, {-0.09817477042468103}, {4}},
    {GateType::CX, {}, {8, 4}},
    {GateType::U1, {0.09817477042468103}, {4}},
    {GateType::CX, {}, {7, 4}},
    {GateType::U1, {-0.19634954084936207}, {4}},
    {GateType::CX, {}, {7, 4}},
    {GateType::U1, {0.19634954084936207}, {4}},
    {GateType::CX, {}, {6, 4}},
    {GateType::U1, {-0.39269908169872414}, {4}},
    {GateType::CX, {}, {6, 4}},
    {GateType::U1, {0.39269908169872414}, {4}},
    {GateType::CX, {}, {5, 4}},
    {GateType::U1, {-0.7853981633974483}, {4}},
    {GateType::CX, {}, {5, 4}},
    {GateType::U2, {0.7853981633974483, -2.356194490192345}, {4}},
    {GateType::U1, {0.39269908169872414}, {5}},
    {GateType::U1, {0.19634954084936207}, {6}},
    {GateType::U1, {0.09817477042468103}, {7}},
    {GateType::U1, {0.04908738521234052}, {8}},
    {GateType::U1, {0.02454369260617026}, {9}},
    {GateType::CX, {}, {9, 3}},
    {GateType::U1, {-0.02454369260617026}, {3}},
    {GateType::CX, {}, {9, 3}},
    {GateType::U1, {0.02454369260617026}, {3}},
    {GateType::CX, {}, {8, 3}},
    {GateType::U1, {-0.04908738521234052}, {3}},
    {GateType::CX, {}, {8, 3}},
    {GateType::U1, {0.04908738521234052}, {3}},
    {GateType::CX, {}, {7, 3}},
    {GateType::U1, {-0.09817477042468103}, {3}},
    {GateType::CX, {}, {7, 3}},
    {GateType::U1, {0.09817477042468103}, {3}},
    {GateType::CX, {}, {6, 3}},
    {GateType::U1, {-0.19634954084936207}, {3}},
    {GateType::CX, {}, {6, 3}},
    {GateType::U1, {0.19634954084936207}, {3}},
    {GateType::CX, {}, {5, 3}},
    {GateType::U1, {-0.39269908169872414}, {3}},
    {GateType::CX, {}, {5, 3}},
    {GateType::U1, {0.39269908169872414}, {3}},
    {GateType::CX, {}, {4, 3}},
    {GateType::U1, {-0.7853981633974483}, {3}},
    {GateType::CX, {}, {4, 3}},
    {GateType::U2, {0.7853981633974483, -2.356194490192345}, {3}},
    {GateType::U1, {0.39269908169872414}, {4}},
    {GateType::U1, {0.19634954084936207}, {5}},
    {GateType::U1, {0.09817477042468103}, {6}},
    {GateType::U1, {0.04908738521234052}, {7}},
    {GateType::U1, {0.02454369260617026}, {8}},
    {GateType::U1, {0.01227184630308513}, {9}},
    {GateType::CX, {}, {9, 2}},
    {GateType::U1, {-0.01227184630308513}, {2}},
    {GateType::CX, {}, {9, 2}},
    {GateType::U1, {0.01227184630308513}, {2}},
    {GateType::CX, {}, {8, 2}},
    {GateType::U1, {-0.02454369260617026}, {2}},
    {GateType::CX, {}, {8, 2}},
    {GateType::U1, {0.02454369260617026}, {2}},
    {GateType::CX, {}, {7, 2}},
    {GateType::U1, {-0.04908738521234052}, {2}},
    {GateType::CX, {}, {7, 2}},
    {GateType::U1, {0.04908738521234052}, {2}},
    {GateType::CX, {}, {6, 2}},
    {GateType::U1, {-0.09817477042468103}, {2}},
    {GateType::CX, {}, {6, 2}},
    {GateType::U1, {0.09817477042468103}, {2}},
    {GateType::CX, {}, {5, 2}},
    {GateType::U1, {-0.19634954084936207}, {2}},
    {GateType::CX, {}, {5, 2}},
    {GateType::U1, {0.19634954084936207}, {2}},
    {GateType::CX, {}, {4, 2}},
    {GateType::U1, {-0.39269908169872414}, {2}},
    {GateType::CX, {}, {4, 2}},
    {GateType::U1, {0.39269908169872414}, {2}},
    {GateType::CX, {}, {3, 2}},
    {GateType::U1, {-0.7853981633974483}, {2}},
    {GateType::CX, {}, {3, 2}},
    {GateType::U2, {0.7853981633974483, -2.356194490192345}, {2}},
    {GateType::U1, {0.39269908169872414}, {3}},
    {GateType::U1, {0.19634954084936207}, {4}},
    {GateType::U1, {0.09817477042468103}, {5}},
    {GateType::U1, {0.04908738521234052}, {6}},
    {GateType::U1, {0.02454369260617026}, {7}},
    {GateType::U1, {0.01227184630308513}, {8}},
    {GateType::U1, {0.006135923151542565}, {9}},
    {GateType::CX, {}, {9, 1}},
    {GateType::U1, {-0.006135923151542565}, {1}},
    {GateType::CX, {}, {9, 1}},
    {GateType::U1, {0.006135923151542565}, {1}},
    {GateType::CX, {}, {8, 1}},
    {GateType::U1, {-0.01227184630308513}, {1}},
    {GateType::CX, {}, {8, 1}},
    {GateType::U1, {0.01227184630308513}, {1}},
    {GateType::CX, {}, {7, 1}},
    {GateType::U1, {-0.02454369260617026}, {1}},
    {GateType::CX, {}, {7, 1}},
    {GateType::U1, {0.02454369260617026}, {1}},
    {GateType::CX, {}, {6, 1}},
    {GateType::U1, {-0.04908738521234052}, {1}},
    {GateType::CX, {}, {6, 1}},
    {GateType::U1, {0.04908738521234052}, {1}},
    {GateType::CX, {}, {5, 1}},
    {GateType::U1, {-0.09817477042468103}, {1}},
    {GateType::CX, {}, {5, 1}},
    {GateType::U1, {0.09817477042468103}, {1}},
    {GateType::CX, {}, {4, 1}},
    {GateType::U1, {-0.19634954084936207}, {1}},
    {GateType::CX, {}, {4, 1}},
    {GateType::U1, {0.19634954084936207}, {1}},
    {GateType::CX, {}, {3, 1}},
    {GateType::U1, {-0.39269908169872414}, {1}},
    {GateType::CX, {}, {3, 1}},
    {GateType::U1, {0.39269908169872414}, {1}},
    {GateType::CX, {}, {2, 1}},
    {GateType::U1, {-0.7853981633974483}, {1}},
    {GateType::CX, {}, {2, 1}},
    {GateType::U2, {0.7853981633974483, -2.356194490192345}, {1}},
    {GateType::U1, {0.39269908169872414}, {2}},
    {GateType::U1, {0.19634954084936207}, {3}},
    {GateType::U1, {0.09817477042468103}, {4}},
    {GateType::U1, {0.04908738521234052}, {5}},
    {GateType::U1, {0.02454369260617026}, {6}},
    {GateType::U1, {0.01227184630308513}, {7}},
    {GateType::U1, {0.006135923151542565}, {8}},
    {GateType::U1, {0.0030679615757712823}, {9}},
    {GateType::CX, {}, {9, 0}},
    {GateType::U1, {-0.0030679615757712823}, {0}},
    {GateType::CX, {}, {9, 0}},
    {GateType::U1, {0.0030679615757712823}, {0}},
    {GateType::CX, {}, {8, 0}},
    {GateType::U1, {-0.006135923151542565}, {0}},
    {GateType::CX, {}, {8, 0}},
    {GateType::U1, {0.006135923151542565}, {0}},
    {GateType::CX, {}, {7, 0}},
    {GateType::U1, {-0.01227184630308513}, {0}},
    {GateType::CX, {}, {7, 0}},
    {GateType::U1, {0.01227184630308513}, {0}},
    {GateType::CX, {}, {6, 0}},
    {GateType::U1, {-0.02454369260617026}, {0}},
    {GateType::CX, {}, {6, 0}},
    {GateType::U1, {0.02454369260617026}, {0}},
    {GateType::CX, {}, {5, 0}},
    {GateType::U1, {-0.04908738521234052}, {0}},
    {GateType::CX, {}, {5, 0}},
    {GateType::U1, {0.04908738521234052}, {0}},
    {GateType::CX, {}, {4, 0}},
    {GateType::U1, {-0.09817477042468103}, {0}},
    {GateType::CX, {}, {4, 0}},
    {GateType::U1, {0.09817477042468103}, {0}},
    {GateType::CX, {}, {3, 0}},
    {GateType::U1, {-0.19634954084936207}, {0}},
    {GateType::CX, {}, {3, 0}},
    {GateType::U1, {0.19634954084936207}, {0}},
    {GateType::CX, {}, {2, 0}},
    {GateType::U1, {-0.39269908169872414}, {0}},
    {GateType::CX, {}, {2, 0}},
    {GateType::U1, {0.39269908169872414}, {0}},
    {GateType::CX, {}, {1, 0}},
    {GateType::U1, {-0.7853981633974483}, {0}},
    {GateType::CX, {}, {1, 0}},
    {GateType::U2, {0.0, -2.356194490192345}, {0}},
    {GateType::CX, {}, {0, 9}},
    {GateType::CX, {}, {1, 8}},
    {GateType::CX, {}, {2, 7}},
    {GateType::CX, {}, {3, 6}},
    {GateType::CX, {}, {4, 5}},
    {GateType::CX, {}, {5, 4}},
    {GateType::CX, {}, {4, 5}},
    {GateType::CX, {}, {6, 3}},
    {GateType::CX, {}, {3, 6}},
    {GateType::CX, {}, {7, 2}},
    {GateType::CX, {}, {2, 7}},
    {GateType::CX, {}, {8, 1}},
    {GateType::CX, {}, {1, 8}},
    {GateType::CX, {}, {9, 0}},
    {GateType::CX, {}, {0, 9}},
};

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

benchmark_result benchmark_ideal(QftSimulator sim, uint64_t shots)
{
    benchmark_result result = {std::vector<uint64_t>(1 << gate_count, 0), {}, 0.0};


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

benchmark_result benchmark_noisy(QftSimulator sim, uint64_t shots)
{
    benchmark_result result = {std::vector<uint64_t>(1 << gate_count, 0), {}, 0.0};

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

benchmark_result benchmark_noisy_tqsim(QftSimulator sim, uint64_t shots)
{
    benchmark_result result = {std::vector<uint64_t>(1 << gate_count, 0), {}, 0.0};

    auto start = std::chrono::high_resolution_clock::now();
    std::vector<SubcircuitConfig> subcircuits = computeSubcircuits(gates, shots, noise::single_error_rate, noise::two_error_rate);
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

int main(int argc, char **argv)
{
    std::cout << "currently does not accept any flags" << std::endl;
    uint64_t shots = 32'000;
    std::mt19937 rng = []
    {
        std::random_device rd;
        std::seed_seq seq{rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd()};
        return std::mt19937(seq);
    }();

    benchmark_result ideal_results = benchmark_ideal(QftSimulator(gen_all_zero_state(gate_count), rng), shots);
    std::cout << "ideal elapsed time: " << ideal_results.elapsed_time_ns << "ns" << std::endl;
    state_t ideal_final_state = std::move(ideal_results.states.front());

    benchmark_result noisy_results = benchmark_noisy(QftSimulator(gen_all_zero_state(gate_count), rng), shots);
    std::cout << "noisy elapsed time: " << noisy_results.elapsed_time_ns << "ns" << std::endl;
    long double noisy_fidelity_sum = 0.0;
    for (const state_t& state : noisy_results.states)
    {
        noisy_fidelity_sum += fidelity(ideal_final_state, state);
    }
    const long double noisy_average_fidelity = noisy_fidelity_sum / noisy_results.states.size();

    // Should be fine to reuse the same mersenne rng since the state has been advanced
    benchmark_result noisy_tqsim_results = benchmark_noisy_tqsim(QftSimulator(gen_all_zero_state(gate_count), rng), shots);
    std::cout << "tqsim noisy elapsed time: " << noisy_tqsim_results.elapsed_time_ns << "ns" << std::endl;
    long double tqsim_fidelity_sum = 0.0;
    for (const state_t& state : noisy_tqsim_results.states)
    {
        tqsim_fidelity_sum += fidelity(ideal_final_state, state);
    }
    const long double tqsim_average_fidelity = tqsim_fidelity_sum / noisy_tqsim_results.states.size();
    std::cout << "noisy average fidelity: "
              << noisy_average_fidelity << std::endl;
    std::cout << "tqsim noisy average fidelity: "
              << tqsim_average_fidelity << std::endl;

    std::cout << "ideal frequencies" << std::endl;
    for (const auto &freq : ideal_results.state_frequencies)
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

    std::cout << "tqsim noisy frequencies:" << std::endl;
    for (const auto &freq : noisy_tqsim_results.state_frequencies)
    {
        std::cout << freq << " ";
    }
    std::cout << std::endl;
    return 0;
}
