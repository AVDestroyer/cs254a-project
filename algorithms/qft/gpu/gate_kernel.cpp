#define GPU_KERNEL
#include "../../../shared/quantum_types.h"
#include "common.h"
#include <vx_spawn2.h>
#include <stdint.h>
// Use the project's complex32_t, which has float real and imag fields.

__kernel void u1_batch(u1_batch_arg_t* __UNIFORM__ arg) {
    const uint32_t tid = blockIdx.x * blockDim.x + threadIdx.x;
    const uint32_t shot = tid / lanes_per_shot;
    const uint32_t lane = tid % lanes_per_shot;
    if (shot >= arg->thread_count ||
        (arg->mask_addr && reinterpret_cast<const uint32_t*>(arg->mask_addr)[shot] == 0))
        return;

    const uint32_t dim = 1u << arg->qubit_count;
    const uint32_t mask = 1u << arg->target;
    auto states = reinterpret_cast<complex32_t*>(arg->states_addr);
    auto state = states + (uint64_t)shot * dim;

    const float c = arg->cos_lambda;
    const float s = arg->sin_lambda;

    for (uint32_t pair = lane * (dim / 2) / lanes_per_shot;
         pair < (lane + 1) * (dim / 2) / lanes_per_shot; ++pair) {
        const uint32_t i = (pair & (mask - 1)) | ((pair & ~(mask - 1)) << 1) | mask;
        const complex32_t a = state[i];
        state[i] = {
            a.real * c - a.imag * s,
            a.real * s + a.imag * c
        };
    }
}

__kernel void u2_batch(u2_batch_arg_t* __UNIFORM__ arg) {
    const uint32_t tid = blockIdx.x * blockDim.x + threadIdx.x;
    const uint32_t shot = tid / lanes_per_shot;
    const uint32_t lane = tid % lanes_per_shot;
    if (shot >= arg->thread_count ||
        (arg->mask_addr && reinterpret_cast<const uint32_t*>(arg->mask_addr)[shot] == 0))
        return;

    const uint32_t dim = 1u << arg->qubit_count;
    const uint32_t mask = 1u << arg->target;
    auto states = reinterpret_cast<complex32_t*>(arg->states_addr);
    auto state = states + (uint64_t)shot * dim;

    constexpr float inv_sqrt2 = 0.7071067811865475244;
    const float m01_re = arg->m01_re;
    const float m01_im = arg->m01_im;
    const float m10_re = arg->m10_re;
    const float m10_im = arg->m10_im;
    const float m11_re = arg->m11_re;
    const float m11_im = arg->m11_im;

    for (uint32_t pair = lane * (dim / 2) / lanes_per_shot;
         pair < (lane + 1) * (dim / 2) / lanes_per_shot; ++pair) {
            const uint32_t i0 = (pair & (mask - 1)) | ((pair & ~(mask - 1)) << 1);
            const uint32_t i1 = i0 + mask;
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

__kernel void cx_batch(cx_batch_arg_t* __UNIFORM__ arg) {
    const uint32_t tid = blockIdx.x * blockDim.x + threadIdx.x;
    const uint32_t shot = tid / lanes_per_shot;
    const uint32_t lane = tid % lanes_per_shot;
    if (shot >= arg->thread_count ||
        (arg->mask_addr && reinterpret_cast<const uint32_t*>(arg->mask_addr)[shot] == 0))
        return;

    const uint32_t dim = 1u << arg->qubit_count;
    const uint32_t control_mask = 1u << arg->control;
    const uint32_t target_mask = 1u << arg->target;
    auto states = reinterpret_cast<complex32_t*>(arg->states_addr);
    auto state = states + (uint64_t)shot * dim;

    const uint32_t lower_bit = arg->control < arg->target ? arg->control : arg->target;
    const uint32_t upper_bit = arg->control < arg->target ? arg->target : arg->control;
    const uint32_t lower_mask = (1u << lower_bit) - 1;
    const uint32_t upper_mask = (1u << upper_bit) - 1;
    for (uint32_t pair = lane * (dim / 4) / lanes_per_shot;
         pair < (lane + 1) * (dim / 4) / lanes_per_shot; ++pair) {
        uint32_t base = (pair & lower_mask) | ((pair & ~lower_mask) << 1);
        base = (base & upper_mask) | ((base & ~upper_mask) << 1);
        const uint32_t i = base | control_mask;
        const uint32_t partner = i | target_mask;
        const complex32_t tmp = state[i];
        state[i] = state[partner];
        state[partner] = tmp;
    }
}

__kernel void unitary_batch(unitary_batch_arg_t* __UNIFORM__ arg) {
    const uint32_t tid = blockIdx.x * blockDim.x + threadIdx.x;
    const uint32_t shot = tid / lanes_per_shot;
    const uint32_t lane = tid % lanes_per_shot;
    if (shot >= arg->thread_count ||
        (arg->mask_addr && reinterpret_cast<const uint32_t*>(arg->mask_addr)[shot] == 0))
        return;

    const uint32_t dim = 1u << arg->qubit_count;
    auto state = reinterpret_cast<complex32_t*>(arg->states_addr) +
                 (uint64_t)shot * dim;
    auto matrix = reinterpret_cast<const complex32_t*>(arg->matrix_addr);
    const uint32_t width = arg->width;

    if (arg->diagonal) {
        for (uint32_t i = lane * dim / lanes_per_shot;
             i < (lane + 1) * dim / lanes_per_shot; ++i) {
            uint32_t local = 0;
            for (uint32_t q = 0; q < width; ++q)
                local |= ((i >> arg->qubits[q]) & 1u) << q;
            const complex32_t a = state[i];
            const complex32_t phase = matrix[local];
            state[i] = {a.real * phase.real - a.imag * phase.imag,
                        a.real * phase.imag + a.imag * phase.real};
        }
        return;
    }

    const uint32_t local_dim = 1u << width;
    uint32_t masks[8] = {};
    uint32_t sorted_qubits[3] = {};
    for (uint32_t q = 0; q < width; ++q)
        sorted_qubits[q] = arg->qubits[q];
    for (uint32_t q = 1; q < width; ++q)
        for (uint32_t p = q; p > 0 && sorted_qubits[p] < sorted_qubits[p - 1]; --p)
        {
            const uint32_t tmp = sorted_qubits[p];
            sorted_qubits[p] = sorted_qubits[p - 1];
            sorted_qubits[p - 1] = tmp;
        }
    for (uint32_t local = 0; local < local_dim; ++local)
        for (uint32_t q = 0; q < width; ++q)
            if (local & (1u << q))
                masks[local] |= 1u << arg->qubits[q];

    if (arg->sparse && width == 2) {
        uint32_t sparse_columns[4][2] = {};
        complex32_t sparse_values[4][2] = {};
        uint32_t row_sizes[4] = {};
        for (uint32_t row = 0; row < 4; ++row)
            for (uint32_t col = 0; col < 4; ++col) {
                const complex32_t value = matrix[row * 4 + col];
                if ((value.real > 1e-12f || value.real < -1e-12f ||
                     value.imag > 1e-12f || value.imag < -1e-12f) &&
                    row_sizes[row] < 2) {
                    const uint32_t slot = row_sizes[row]++;
                    sparse_columns[row][slot] = col;
                    sparse_values[row][slot] = value;
                }
            }

        for (uint32_t group = lane * (dim / 4) / lanes_per_shot;
             group < (lane + 1) * (dim / 4) / lanes_per_shot; ++group) {
            uint32_t base = group;
            for (uint32_t q = 0; q < 2; ++q) {
                const uint32_t lower = (1u << sorted_qubits[q]) - 1u;
                base = (base & lower) | ((base & ~lower) << 1);
            }
            complex32_t input[4];
            for (uint32_t col = 0; col < 4; ++col)
                input[col] = state[base | masks[col]];
            for (uint32_t row = 0; row < 4; ++row) {
                float real = 0.0f;
                float imag = 0.0f;
                for (uint32_t slot = 0; slot < row_sizes[row]; ++slot) {
                    const complex32_t a = input[sparse_columns[row][slot]];
                    const complex32_t m = sparse_values[row][slot];
                    real += m.real * a.real - m.imag * a.imag;
                    imag += m.real * a.imag + m.imag * a.real;
                }
                state[base | masks[row]] = {real, imag};
            }
        }
        return;
    }

    for (uint32_t group = lane * (dim / local_dim) / lanes_per_shot;
         group < (lane + 1) * (dim / local_dim) / lanes_per_shot; ++group) {
        // Insert zero bits at the gate's qubits to visit each group once.
        uint32_t base = group;
        for (uint32_t q = 0; q < width; ++q)
        {
            const uint32_t lower = (1u << sorted_qubits[q]) - 1u;
            base = (base & lower) | ((base & ~lower) << 1);
        }
        complex32_t input[8];
        for (uint32_t col = 0; col < local_dim; ++col)
            input[col] = state[base | masks[col]];
        for (uint32_t row = 0; row < local_dim; ++row) {
            float real = 0.0f;
            float imag = 0.0f;
            for (uint32_t col = 0; col < local_dim; ++col) {
                const complex32_t a = input[col];
                const complex32_t m = matrix[row * local_dim + col];
                real += m.real * a.real - m.imag * a.imag;
                imag += m.real * a.imag + m.imag * a.real;
            }
            state[base | masks[row]] = {real, imag};
        }
    }
}
