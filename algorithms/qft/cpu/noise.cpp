#include <cstdint>
#include <random>
#include <utility>

#include "noise.h"

namespace
{

    // 0 = I, 1 = X, 2 = Y, 3 = Z
    void apply_pauli(state_t &state, int pauli, std::uint32_t target)
    {
        if (pauli == 0)
        {
            return;
        }

        const std::size_t n = state.size();
        const std::size_t mask = std::size_t{1} << target;
        const std::size_t step = mask << 1;

        if (pauli == 1)
        { // X
            for (std::size_t base = 0; base < n; base += step)
            {
                for (std::size_t offset = 0; offset < mask; ++offset)
                {
                    std::swap(state[base + offset], state[base + offset + mask]);
                }
            }
        }
        else if (pauli == 2)
        { // Y
            for (std::size_t base = 0; base < n; base += step)
            {
                for (std::size_t offset = 0; offset < mask; ++offset)
                {
                    const std::size_t i0 = base + offset;
                    const std::size_t i1 = i0 + mask;
                    const complex_t a0 = state[i0];
                    const complex_t a1 = state[i1];
                    state[i0] = {a1.imag, -a1.real};
                    state[i1] = {-a0.imag, a0.real};
                }
            }
        }
        else if (pauli == 3)
        { // Z
            for (std::size_t base = 0; base < n; base += step)
            {
                for (std::size_t offset = 0; offset < mask; ++offset)
                {
                    complex_t &a1 = state[base + offset + mask];
                    a1.real = -a1.real;
                    a1.imag = -a1.imag;
                }
            }
        }
    }

} // namespace

namespace noise
{
    int sample_depolarizing_1q(double p, std::mt19937 &rng)
    {
        std::uniform_real_distribution<double> prob_dist(0.0, 1.0);
        if (prob_dist(rng) >= p)
        {
            return 0;
        }

        // Uniformly choose from {X, Y, Z}
        std::uniform_int_distribution<int> pauli_dist(1, 3);
        return pauli_dist(rng);
    }

    int sample_depolarizing_2q(double p, std::mt19937 &rng)
    {
        std::uniform_real_distribution<double> prob_dist(0.0, 1.0);
        if (prob_dist(rng) >= p)
        {
            return 0;
        }

        // Uniformly choose from the 15 non-identity Pauli pairs in {I, X, Y, Z}^2 \ {II}
        std::uniform_int_distribution<int> pauli_dist(1, 15);
        return pauli_dist(rng);
    }

    void apply_depolarizing_1q(state_t &state, int code, std::uint32_t target)
    {
        apply_pauli(state, code, target);
    }

    void apply_depolarizing_2q(state_t &state, int code, std::uint32_t q0, std::uint32_t q1)
    {
        apply_pauli(state, code & 3, q0);
        apply_pauli(state, code >> 2, q1);
    }

    void depolarizing_1q(state_t &state, double p, std::uint32_t target, std::mt19937 &rng)
    {
        apply_depolarizing_1q(state, sample_depolarizing_1q(p, rng), target);
    }

    void depolarizing_2q(state_t &state, double p, std::uint32_t q0, std::uint32_t q1, std::mt19937 &rng)
    {
        apply_depolarizing_2q(state, sample_depolarizing_2q(p, rng), q0, q1);
    }
}
