#ifndef QUANTUM_SIMULATOR_NOISE_KERNEL_H
#define QUANTUM_SIMULATOR_NOISE_KERNEL_H

#include <stdint.h>

struct noise_kernel_arg_t {
    uint64_t input_addr;
    uint64_t output_addr;
    uint32_t state_size;
    uint32_t first_qubit;
    uint32_t second_qubit;
    uint32_t first_pauli;
    uint32_t second_pauli;
};

#endif
