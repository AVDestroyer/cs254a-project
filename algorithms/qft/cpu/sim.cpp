#include "sim.h"

#include <iostream>

QftSimulator::QftSimulator(state_t starting_state) : starting_state{starting_state}
{
}

std::vector<gpu_sim_stats> QftSimulator::run(uint64_t shots)
{
    std::vector<gpu_sim_stats> results = {};
    for (uint64_t shot = 0; shot < shots; shot++) {
        std::cout << "running shot" << shot << std::endl;

    }
    return results;
}