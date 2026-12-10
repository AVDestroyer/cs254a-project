#include "sim.h"
#include "gate.h"
#include "noise.h"
#include "../../../tqsim/subcircuit.h"
#include "../../../shared/quantum_types.h"

#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include <stdexcept>
#include <random>
#include <iterator>
#include <utility>

QftSimulator::QftSimulator(state_t starting_state, std::mt19937 &rng) : starting_state{starting_state}, rng{rng}
{
}

namespace
{
    void save_state_txt(const state_t &state, const std::string &path)
    {
        std::ofstream out(path);
        out << std::setprecision(17);
        for (const complex_t &amp : state)
        {
            out << amp.real << ' ' << amp.imag << '\n';
        }
    }
} /* namespace */

std::vector<cpu_sim_stats> QftSimulator::run_ideal(uint64_t shots, std::vector<Gate> gates)
{
    std::vector<cpu_sim_stats> results = {};
    results.reserve(shots);
    for (uint64_t shot = 0; shot < shots; shot++)
    {
        cpu_sim_stats result{0};
        state_t working_state = this->starting_state;

        for (const auto &gate : gates)
        {
            if (gate.type == GateType::U1)
            {
                u1_gate(working_state, gate.params[0], gate.args[0]);
            }
            else if (gate.type == GateType::U2)
            {
                u2_gate(working_state, gate.params[0], gate.params[1], gate.args[0]);
            }
            else if (gate.type == GateType::CX)
            {
                cx_gate(working_state, gate.args[0], gate.args[1]);
            }
            else
            {
                throw std::runtime_error("Unrecognized gate type");
            }
        }
        result.state_index = sample_state(working_state, this->rng);
        result.final_state = std::move(working_state);
        results.push_back(std::move(result));
    }
    return results;
}

std::vector<cpu_sim_stats> QftSimulator::run_noisy(uint64_t shots, std::vector<Gate> gates)
{
    std::vector<cpu_sim_stats> results = {};
    results.reserve(shots);
    for (uint64_t shot = 0; shot < shots; shot++)
    {
        cpu_sim_stats result{0};
        state_t working_state = this->starting_state;

        for (const auto &gate : gates)
        {
            if (gate.type == GateType::U1)
            {
                u1_gate(working_state, gate.params[0], gate.args[0]);
                noise::depolarizing_1q(working_state, noise::single_error_rate, gate.args[0], this->rng);
            }
            else if (gate.type == GateType::U2)
            {
                u2_gate(working_state, gate.params[0], gate.params[1], gate.args[0]);
                noise::depolarizing_1q(working_state, noise::single_error_rate, gate.args[0], this->rng);
            }
            else if (gate.type == GateType::CX)
            {
                cx_gate(working_state, gate.args[0], gate.args[1]);
                noise::depolarizing_2q(working_state, noise::two_error_rate, gate.args[0], gate.args[1], this->rng);
            }
            else
            {
                throw std::runtime_error("Unrecognized gate type");
            }
        }
        // for (const auto &complex : working_state)
        // {
        //     std::cout << complex.real << " + " << complex.imag << "i" << std::endl;
        // }
        result.state_index = sample_state(working_state, this->rng);
        result.final_state = std::move(working_state);
        results.push_back(std::move(result));
    }
    return results;
}

namespace
{
    std::vector<cpu_sim_stats> simulate_recursive(
        const std::vector<SubcircuitConfig> &subcircuits,
        const std::vector<Gate> &gates,
        const state_t &running_state,
        uint64_t depth,
        uint64_t gate_start_idx,
        std::mt19937 rng)
    {
        std::vector<cpu_sim_stats> results = {};
        for (uint64_t branch = 0; branch < subcircuits[depth].shot_count; branch++)
        {
            state_t working_state = running_state;
            for (uint64_t i = gate_start_idx; i < gate_start_idx + subcircuits[depth].gate_count; i++)
            {
                Gate gate = gates[i];
                if (gate.type == GateType::U1)
                {
                    u1_gate(working_state, gate.params[0], gate.args[0]);
                    noise::depolarizing_1q(working_state, noise::single_error_rate, gate.args[0], rng);
                }
                else if (gate.type == GateType::U2)
                {
                    u2_gate(working_state, gate.params[0], gate.params[1], gate.args[0]);
                    noise::depolarizing_1q(working_state, noise::single_error_rate, gate.args[0], rng);
                }
                else if (gate.type == GateType::CX)
                {
                    cx_gate(working_state, gate.args[0], gate.args[1]);
                    noise::depolarizing_2q(working_state, noise::two_error_rate, gate.args[0], gate.args[1], rng);
                }
                else
                {
                    throw std::runtime_error("Unrecognized gate type");
                }
            }

            if (depth == subcircuits.size() - 1)
            {
                // We are at bottom of simulation tree; save results
                cpu_sim_stats result{0};
                result.state_index = sample_state(working_state, rng);
                result.final_state = std::move(working_state);
                results.push_back(std::move(result));
            }
            else
            {
                std::vector<cpu_sim_stats> sub_results = simulate_recursive(
                    subcircuits,
                    gates,
                    working_state,
                    depth + 1,
                    gate_start_idx + subcircuits[depth].gate_count,
                    rng);
                results.insert(results.end(),
                    std::make_move_iterator(sub_results.begin()),
                    std::make_move_iterator(sub_results.end()));
            }
        }
        return results;
    }
} // namespace

std::vector<cpu_sim_stats> QftSimulator::run_noisy_tqsim(const std::vector<SubcircuitConfig> &subcircuits, const std::vector<Gate> &gates)
{

    return simulate_recursive(subcircuits, gates, this->starting_state, 0, 0, this->rng);
}
