#include "sim.h"
#include "gate.h"
#include "noise.h"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include <stdexcept>
#include <random>
#include <ctime>
#include <chrono>

QftSimulator::QftSimulator(state_t starting_state) : starting_state{starting_state}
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

namespace {
    state_t noiseless_run(state_t working_state, std::vector<Gate> gates) {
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
        return working_state;
    }
}
std::vector<cpu_sim_stats> QftSimulator::run(uint64_t shots, std::vector<Gate> gates)
{
    std::vector<cpu_sim_stats> results = {};
    state_t ideal_state = noiseless_run(this->starting_state, gates);
    // save_state_txt(ideal_state, "/tmp/cpu-sim-state");
    for (uint64_t shot = 0; shot < shots; shot++)
    {
        cpu_sim_stats result{0};
        state_t working_state = this->starting_state;
        std::mt19937 rng(time(nullptr));
        auto start = std::chrono::high_resolution_clock::now();
        for (const auto &gate : gates)
        {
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
        auto end = std::chrono::high_resolution_clock::now();
        result.elapsed_time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
        // for (const auto &complex : working_state)
        // {
        //     std::cout << complex.real << " + " << complex.imag << "i" << std::endl;
        // }
        results.push_back(result);
    }
    return results;
}