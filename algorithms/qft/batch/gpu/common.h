#ifndef QFT_BATCH_GPU_COMMON_H
#define QFT_BATCH_GPU_COMMON_H

#include "../../single/gpu/common.h"

#include <stdint.h>

enum qft_batch_op_t : uint32_t {
    QFT_BATCH_STAGE = 0,
    QFT_BATCH_SWAP = 1,
};

struct qft_batch_manual_arg_t {
    uint64_t state_addr;
    uint64_t phase_addr;
    uint32_t amplitude_count;
    uint32_t pair_count;
    uint32_t batch_size;
    uint32_t target_qubit;
    uint32_t other_qubit;
    uint32_t phase_shift;
    uint32_t op_type;
};

struct qft_batch_ell_arg_t {
    uint64_t input_addr;
    uint64_t output_addr;
    uint64_t columns_addr;
    uint64_t values_addr;
    uint32_t amplitude_count;
    uint32_t batch_size;
};

#endif
