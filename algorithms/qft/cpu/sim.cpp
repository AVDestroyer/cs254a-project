#include "../shared/quantum_types.h"
#include "sim.h"

#include <iostream>

QftSimulator::QftSimulator(state_t starting_state) : starting_state{starting_state}
{
}

std::vector<gpu_sim_stats> QftSimulator::run(uint64_t shots)
{
    std::cout << "running" << shots << "shots" << std::endl;
    return {};
}