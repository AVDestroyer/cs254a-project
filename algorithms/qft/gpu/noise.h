#include "../../../shared/quantum_types.h"
#include <random>

namespace noise
{
    // Error rates copied from https://github.com/meng937/TQSim
    const double single_error_rate = 0.001;
    const double two_error_rate = 0.015;

    void depolarizing_1q(state_t &state, double p, std::uint32_t target, std::mt19937 &rng);

    void depolarizing_2q(state_t &state, double p, std::uint32_t q0, std::uint32_t q1, std::mt19937 &rng);
}
