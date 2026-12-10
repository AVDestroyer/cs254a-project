#include <vortex2.h>
#include <VX_types.h>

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
    
    return results;
}