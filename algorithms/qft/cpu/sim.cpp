#include "sim.h"
#include <iostream>
#include "gate.h"
QftSimulator::QftSimulator(state_t starting_state) : starting_state{starting_state}
{
}

std::vector<gpu_sim_stats> QftSimulator::run(uint64_t shots, std::vector<Gate> gates)
{
    std::vector<gpu_sim_stats> results = {};
    for (uint64_t shot = 0; shot < shots; shot++) {
        state_t working_state = this->starting_state; // This is an actual copy I hope
        for (const auto& complex: working_state) {
            std::cout << complex.real << " + " << complex.imag << "i" << std::endl;
        }
        for (const auto& gate:gates) {
            if (gate.type == GateType::U1) {
                u1_gate(working_state, gate.params[0], gate.args[0]);
            }
            else if (gate.type == GateType::U2) {
                u2_gate(working_state, gate.params[0], gate.params[1], gate.args[0]);
            }
            else if (gate.type == GateType::CX) {
                cx_gate(working_state, gate.args[0], gate.args[1]);
            }
        }
        for (const auto& complex: working_state) {
            std::cout << complex.real << " + " << complex.imag << "i" << std::endl;
        }
    }
    return results;
}