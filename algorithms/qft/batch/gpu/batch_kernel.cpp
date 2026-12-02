#include <vx_spawn2.h>

#include "common.h"

// State layout is [amplitude][batch], with batch contiguous.
__kernel void qft_batch_manual(qft_batch_manual_arg_t* __UNIFORM__ arg) {
    auto state = reinterpret_cast<complex_t*>(arg->state_addr);
    const uint32_t stride = gridDim.x * blockDim.x;
    if (arg->op_type == QFT_BATCH_STAGE) {
        const auto phases = reinterpret_cast<const complex_t*>(arg->phase_addr);
        const uint32_t distance = 1u << arg->target_qubit;
        constexpr float inverse_sqrt_two = 0.7071067811865475f;
        const uint32_t tasks = arg->pair_count * arg->batch_size;
        for (uint32_t task = blockIdx.x * blockDim.x + threadIdx.x;
             task < tasks; task += stride) {
            const uint32_t pair = task / arg->batch_size;
            const uint32_t batch = task % arg->batch_size;
            const uint32_t low = pair & (distance - 1u);
            const uint32_t high = pair >> arg->target_qubit;
            const uint32_t zero_index =
                ((high << (arg->target_qubit + 1u)) | low) * arg->batch_size + batch;
            const uint32_t one_index = zero_index + distance * arg->batch_size;
            const complex_t zero = state[zero_index];
            const complex_t one = state[one_index];
            const complex_t phase = phases[low << arg->phase_shift];
            const complex_t difference = {
                (zero.real - one.real) * inverse_sqrt_two,
                (zero.imag - one.imag) * inverse_sqrt_two,
            };
            state[zero_index] = {
                (zero.real + one.real) * inverse_sqrt_two,
                (zero.imag + one.imag) * inverse_sqrt_two,
            };
            state[one_index] = {
                difference.real * phase.real - difference.imag * phase.imag,
                difference.real * phase.imag + difference.imag * phase.real,
            };
        }
    } else if (arg->op_type == QFT_BATCH_SWAP) {
        const uint32_t first_mask = 1u << arg->target_qubit;
        const uint32_t second_mask = 1u << arg->other_qubit;
        const uint32_t tasks = arg->amplitude_count * arg->batch_size;
        for (uint32_t task = blockIdx.x * blockDim.x + threadIdx.x;
             task < tasks; task += stride) {
            const uint32_t amplitude = task / arg->batch_size;
            if ((amplitude & first_mask) != 0u &&
                (amplitude & second_mask) == 0u) {
                const uint32_t partner = amplitude ^ first_mask ^ second_mask;
                const uint32_t partner_index =
                    partner * arg->batch_size + task % arg->batch_size;
                const complex_t value = state[task];
                state[task] = state[partner_index];
                state[partner_index] = value;
            }
        }
    }
}

// Two ELL slots per output row. A swap uses only the first slot and marks the
// second column UINT32_MAX. Each thread computes one output amplitude/run.
__kernel void qft_batch_ell(qft_batch_ell_arg_t* __UNIFORM__ arg) {
    const auto input = reinterpret_cast<const complex_t*>(arg->input_addr);
    auto output = reinterpret_cast<complex_t*>(arg->output_addr);
    const auto columns = reinterpret_cast<const uint32_t*>(arg->columns_addr);
    const auto values = reinterpret_cast<const complex_t*>(arg->values_addr);
    const uint32_t tasks = arg->amplitude_count * arg->batch_size;
    const uint32_t stride = gridDim.x * blockDim.x;
    for (uint32_t task = blockIdx.x * blockDim.x + threadIdx.x;
         task < tasks; task += stride) {
        const uint32_t row = task / arg->batch_size;
        const uint32_t batch = task % arg->batch_size;
        complex_t sum = {0.0f, 0.0f};
        for (uint32_t slot = 0; slot < 2u; ++slot) {
            const uint32_t index = row * 2u + slot;
            const uint32_t column = columns[index];
            if (column == UINT32_MAX) continue;
            const complex_t value = input[column * arg->batch_size + batch];
            const complex_t weight = values[index];
            sum.real += weight.real * value.real - weight.imag * value.imag;
            sum.imag += weight.real * value.imag + weight.imag * value.real;
        }
        output[task] = sum;
    }
}
