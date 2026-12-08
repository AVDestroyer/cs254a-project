#include <vx_spawn2.h>

#include "common.h"

// Fuse H(target) and every following controlled phase with that target.
// Their combined phase on the target=1 output is exp(i*pi*low/2^target),
// where low contains the control bits below target. The host uploads a table
// for the largest target; phase_shift indexes that table at smaller targets.
__kernel void qft_fused_stage(fused_stage_arg_t* __UNIFORM__ arg) {
    auto state = reinterpret_cast<complex_t*>(arg->state_addr);
    const auto phase_table = reinterpret_cast<const complex_t*>(arg->phase_addr);
    const uint32_t distance = 1u << arg->target_qubit;
    constexpr float inverse_sqrt_two = 0.7071067811865475f;
    const uint32_t stride = gridDim.x * blockDim.x;
    for (uint32_t pair = blockIdx.x * blockDim.x + threadIdx.x;
         pair < arg->pair_count; pair += stride) {
        const uint32_t low = pair & (distance - 1u);
        const uint32_t high = pair >> arg->target_qubit;
        const uint32_t zero_index = (high << (arg->target_qubit + 1u)) | low;
        const uint32_t one_index = zero_index | distance;
        const complex_t zero = state[zero_index];
        const complex_t one = state[one_index];
        const complex_t phase = phase_table[low << arg->phase_shift];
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
}
