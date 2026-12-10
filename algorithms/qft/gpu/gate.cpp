#include <vx_spawn2.h>
#include <math.h>
#include <stdint.h>

// Use the project's complex_t, which has double real and imag fields.

struct u1_batch_arg_t {
    uint64_t states_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t target;
    double lambda;
};

struct u2_batch_arg_t {
    uint64_t states_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t target;
    double phi;
    double lambda;
};

struct cx_batch_arg_t {
    uint64_t states_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t control;
    uint32_t target;
};

__kernel void u1_batch(u1_batch_arg_t* __UNIFORM__ arg) {
    const uint64_t tid =
        (uint64_t)blockIdx.x * blockDim.x + threadIdx.x;
    if (tid >= arg->thread_count)
        return;

    const uint64_t dim = 1ull << arg->qubit_count;
    const uint64_t mask = 1ull << arg->target;
    auto states = reinterpret_cast<complex_t*>(arg->states_addr);
    auto state = states + tid * dim;

    const double c = cos(arg->lambda);
    const double s = sin(arg->lambda);

    for (uint64_t i = 0; i < dim; ++i) {
        if ((i & mask) != 0) {
            const complex_t a = state[i];
            state[i] = {a.real * c - a.imag * s,
                        a.real * s + a.imag * c};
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
    auto states = reinterpret_cast<complex_t*>(arg->states_addr);
    auto state = states + tid * dim;

    const double inv_sqrt2 = 0.7071067811865475244;
    const double m01_re = -cos(arg->lambda) * inv_sqrt2;
    const double m01_im = -sin(arg->lambda) * inv_sqrt2;
    const double m10_re =  cos(arg->phi) * inv_sqrt2;
    const double m10_im =  sin(arg->phi) * inv_sqrt2;
    const double m11_re =  cos(arg->phi + arg->lambda) * inv_sqrt2;
    const double m11_im =  sin(arg->phi + arg->lambda) * inv_sqrt2;

    for (uint64_t base = 0; base < dim; base += step) {
        for (uint64_t offset = 0; offset < mask; ++offset) {
            const uint64_t i0 = base + offset;
            const uint64_t i1 = i0 + mask;
            const complex_t a0 = state[i0];
            const complex_t a1 = state[i1];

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
    auto states = reinterpret_cast<complex_t*>(arg->states_addr);
    auto state = states + tid * dim;

    for (uint64_t i = 0; i < dim; ++i) {
        if ((i & control_mask) != 0 && (i & target_mask) == 0) {
            const uint64_t partner = i | target_mask;
            const complex_t tmp = state[i];
            state[i] = state[partner];
            state[partner] = tmp;
        }
    }
}