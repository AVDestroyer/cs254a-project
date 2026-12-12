#ifndef QUANTUM_SIMULATOR_GPU_COMMON_H
#define QUANTUM_SIMULATOR_GPU_COMMON_H
#include <stdint.h>

// The configured Vortex core has 16 resident lanes. They cooperate on one shot.
constexpr uint32_t lanes_per_shot = 16;

struct u1_batch_arg_t {
    uint64_t states_addr;
    uint64_t mask_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t target;
    float cos_lambda;
    float sin_lambda;
};

struct u2_batch_arg_t {
    uint64_t states_addr;
    uint64_t mask_addr;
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
    uint64_t mask_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t control;
    uint32_t target;
};

struct unitary_batch_arg_t {
    uint64_t states_addr;
    uint64_t mask_addr;
    uint64_t matrix_addr;
    uint32_t qubit_count;
    uint32_t thread_count;
    uint32_t width;
    uint32_t diagonal;
    uint32_t sparse;
    uint32_t qubits[32];
};

// Launch one 16-thread block per shot; its four warps process amplitude groups
// in tiles of 16 columns. The sparse kernel receives packed FP16 coefficients
// and metadata at matrix_addr; the dense kernel receives complex32_t values.
struct unitary_tcu_arg_t {
    uint64_t states_addr;
    uint64_t mask_addr;
    uint64_t matrix_addr;
    uint32_t qubit_count;
    uint32_t shot_count;
    uint32_t width;
    uint32_t qubits[3];
};

#endif // QUANTUM_SIMULATOR_GPU_COMMON_H
