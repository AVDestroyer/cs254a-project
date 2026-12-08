#include <cmath>
#include <cstdint>
#include <utility>
#include "gate.h"
#include "../../../shared/quantum_types.h"

// I had gemini generate these gates so I'm not sure if they're correct

void u1_gate(state_t& state, double lambda, std::uint32_t target) {
    const std::size_t n = state.size();
    const std::size_t mask = std::size_t{1} << target;
    const std::size_t step = mask << 1;

    const double c = std::cos(lambda);
    const double s = std::sin(lambda);

    for (std::size_t base = 0; base < n; base += step) {
        for (std::size_t offset = 0; offset < mask; ++offset) {
            complex_t& a1 = state[base + offset + mask];
            const double re = a1.real * c - a1.imag * s;
            const double im = a1.real * s + a1.imag * c;
            a1.real = re;
            a1.imag = im;
        }
    }
}

void u2_gate(state_t& state, double phi, double lambda, std::uint32_t target) {
    const std::size_t n = state.size();
    const std::size_t mask = std::size_t{1} << target;
    const std::size_t step = mask << 1;

    const double inv_sqrt2 = 1.0 / std::sqrt(2.0);
    const double m01_re = -std::cos(lambda) * inv_sqrt2;
    const double m01_im = -std::sin(lambda) * inv_sqrt2;
    const double m10_re =  std::cos(phi) * inv_sqrt2;
    const double m10_im =  std::sin(phi) * inv_sqrt2;
    const double m11_re =  std::cos(phi + lambda) * inv_sqrt2;
    const double m11_im =  std::sin(phi + lambda) * inv_sqrt2;

    for (std::size_t base = 0; base < n; base += step) {
        for (std::size_t offset = 0; offset < mask; ++offset) {
            const std::size_t i0 = base + offset;
            const std::size_t i1 = i0 + mask;

            const complex_t a0 = state[i0];
            const complex_t a1 = state[i1];

            state[i0] = {
                inv_sqrt2 * a0.real + (m01_re * a1.real - m01_im * a1.imag),
                inv_sqrt2 * a0.imag + (m01_re * a1.imag + m01_im * a1.real)
            };
            state[i1] = {
                (m10_re * a0.real - m10_im * a0.imag) + (m11_re * a1.real - m11_im * a1.imag),
                (m10_re * a0.imag + m10_im * a0.real) + (m11_re * a1.imag + m11_im * a1.real)
            };
        }
    }
}

void cx_gate(state_t& state, std::uint32_t control, std::uint32_t target) {
    const std::size_t n = state.size();
    const std::size_t ctrl_mask = std::size_t{1} << control;
    const std::size_t targ_mask = std::size_t{1} << target;
    const std::size_t step = targ_mask << 1;

    for (std::size_t base = 0; base < n; base += step) {
        for (std::size_t offset = 0; offset < targ_mask; ++offset) {
            const std::size_t i0 = base + offset;
            if (i0 & ctrl_mask) {
                std::swap(state[i0], state[i0 + targ_mask]);
            }
        }
    }
}