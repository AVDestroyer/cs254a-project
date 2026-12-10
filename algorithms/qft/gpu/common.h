#ifndef QUANTUM_SIMULATOR_GPU_COMMON_H
#define QUANTUM_SIMULATOR_GPU_COMMON_H
#include <stdint.h>

struct u1_batch_arg_t {
    uint64_t states_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t target;
    float cos_lambda;
    float sin_lambda;
};

struct u2_batch_arg_t {
    uint64_t states_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t target;
    float m01_re; // -cos(lambda) / sqrt(2)
    float m01_im; // -sin(lambda) / sqrt(2)
    float m10_re; //  cos(phi) / sqrt(2)
    float m10_im; //  sin(phi) / sqrt(2)
    float m11_re; //  cos(phi + lambda) / sqrt(2)
    float m11_im; //  sin(phi + lambda) / sqrt(2)
};

struct cx_batch_arg_t {
    uint64_t states_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t control;
    uint32_t target;
};

#endif // QUANTUM_SIMULATOR_GPU_COMMON_H