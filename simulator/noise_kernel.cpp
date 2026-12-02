#include <vx_spawn2.h>

#include "noise_kernel.h"
#include "state.h"

__kernel void pauli_noise(noise_kernel_arg_t* __UNIFORM__ arg) {
    const auto input = reinterpret_cast<const complex_t*>(arg->input_addr);
    auto output = reinterpret_cast<complex_t*>(arg->output_addr);
    const uint32_t flip = ((arg->first_pauli == 1u || arg->first_pauli == 2u)
                           ? (1u << arg->first_qubit) : 0u) |
                          ((arg->second_pauli == 1u || arg->second_pauli == 2u)
                           ? (1u << arg->second_qubit) : 0u);
    const uint32_t stride = gridDim.x * blockDim.x;
    for (uint32_t index = blockIdx.x * blockDim.x + threadIdx.x;
         index < arg->state_size; index += stride) {
        const uint32_t source = index ^ flip;
        const complex_t value = input[source];
        const uint32_t first_bit = (source >> arg->first_qubit) & 1u;
        const uint32_t second_bit = (source >> arg->second_qubit) & 1u;
        uint32_t phase = 0;
        if (arg->first_pauli == 2u) phase += first_bit ? 3u : 1u;
        if (arg->first_pauli == 3u && first_bit) phase += 2u;
        if (arg->second_pauli == 2u) phase += second_bit ? 3u : 1u;
        if (arg->second_pauli == 3u && second_bit) phase += 2u;
        switch (phase & 3u) {
        case 0u: output[index] = value; break;
        case 1u: output[index] = {-value.imag, value.real}; break;
        case 2u: output[index] = {-value.real, -value.imag}; break;
        default: output[index] = {value.imag, -value.real}; break;
        }
    }
}
