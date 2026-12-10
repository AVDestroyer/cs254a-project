#define GPU_KERNEL
#include "../../../shared/quantum_types.h"
#include "common.h"
#include <vx_spawn2.h>
#include <stdint.h>
// Use the project's complex32_t, which has float real and imag fields.

__kernel void u1_batch(u1_batch_arg_t* __UNIFORM__ arg) {
    const uint64_t tid =
        (uint64_t)blockIdx.x * blockDim.x + threadIdx.x;
    if (tid >= arg->thread_count)
        return;

    const uint64_t dim = 1ull << arg->qubit_count;
    const uint64_t mask = 1ull << arg->target;
    const uint64_t step = mask << 1;
    auto states = reinterpret_cast<complex32_t*>(arg->states_addr);
    auto state = states + tid * dim;

    const float c = arg->cos_lambda;
    const float s = arg->sin_lambda;

    for (uint64_t base = mask; base < dim; base += step) {
        for (uint64_t offset = 0; offset < mask; ++offset) {
            const uint64_t i = base + offset;
            const complex32_t a = state[i];
            state[i] = {
                a.real * c - a.imag * s,
                a.real * s + a.imag * c
            };
        }
    }
}

__kernel void u2_batch(u2_batch_arg_t* __UNIFORM__ arg) {
    const uint64_t tid =
        (uint64_t)blockIdx.x * blockDim.x + threadIdx.x;
    if (tid >= arg->thread_count)
        return;

    const uint64_t dim = 1ull << arg->qubit_count;
    const uint64_t mask = 1ull << arg->target;
    const uint64_t step = mask << 1;
    auto states = reinterpret_cast<complex32_t*>(arg->states_addr);
    auto state = states + tid * dim;

    constexpr float inv_sqrt2 = 0.7071067811865475244;
    const float m01_re = arg->m01_re;
    const float m01_im = arg->m01_im;
    const float m10_re = arg->m10_re;
    const float m10_im = arg->m10_im;
    const float m11_re = arg->m11_re;
    const float m11_im = arg->m11_im;

    for (uint64_t base = 0; base < dim; base += step) {
        for (uint64_t offset = 0; offset < mask; ++offset) {
            const uint64_t i0 = base + offset;
            const uint64_t i1 = i0 + mask;
            const complex32_t a0 = state[i0];
            const complex32_t a1 = state[i1];

            state[i0] = {
                inv_sqrt2 * a0.real + m01_re * a1.real - m01_im * a1.imag,
                inv_sqrt2 * a0.imag + m01_re * a1.imag + m01_im * a1.real
            };
            state[i1] = {
                m10_re * a0.real - m10_im * a0.imag +
                    m11_re * a1.real - m11_im * a1.imag,
                m10_re * a0.imag + m10_im * a0.real +
                    m11_re * a1.imag + m11_im * a1.real
            };
        }
    }
}

__kernel void cx_batch(cx_batch_arg_t* __UNIFORM__ arg) {
    const uint64_t tid =
        (uint64_t)blockIdx.x * blockDim.x + threadIdx.x;
    if (tid >= arg->thread_count)
        return;

    const uint64_t dim = 1ull << arg->qubit_count;
    const uint64_t control_mask = 1ull << arg->control;
    const uint64_t target_mask = 1ull << arg->target;
    auto states = reinterpret_cast<complex32_t*>(arg->states_addr);
    auto state = states + tid * dim;

    for (uint64_t i = 0; i < dim; ++i) {
        if ((i & control_mask) != 0 && (i & target_mask) == 0) {
            const uint64_t partner = i | target_mask;
            const complex32_t tmp = state[i];
            state[i] = state[partner];
            state[partner] = tmp;
        }
    }
}