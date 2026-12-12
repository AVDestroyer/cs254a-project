#include "common.h"

#ifdef VX_CFG_EXT_TCU_ENABLE

#define GPU_KERNEL
#include "../../../shared/quantum_types.h"
#include <vx_spawn2.h>
#include <vx_tensor.h>

namespace vt = vortex::tensor;
using tcu = vt::wmma_context<VX_CFG_NUM_THREADS, vt::fp16, vt::fp32>;

// With four lanes per warp, one warp computes an 8x4 output tile.
static_assert(tcu::tileM == 8 && tcu::tileN == 4 && tcu::tileK == 8,
              "unitary_tcu_batch requires 8x4x8 FP16 MMA tiles");

static uint16_t fp16_bits(float value) {
    const _Float16 half = static_cast<_Float16>(value);
    uint16_t bits;
    __builtin_memcpy(&bits, &half, sizeof(bits));
    return bits;
}

struct alignas(16) UnitaryTcuScratch {
    uint16_t unitary_real[8 * 8];
    uint16_t unitary_imag[8 * 8];
    uint16_t unitary_neg_imag[8 * 8];
    uint16_t input_real[8 * 16];
    uint16_t input_imag[8 * 16];
    float output_real[8 * 16];
    float output_imag[8 * 16];
};

// Each block handles one shot, processing 16 amplitude groups at a time. The
// only global data are the row-major complex unitary and the shot statevectors.
__kernel void unitary_tcu_batch(unitary_tcu_arg_t* __UNIFORM__ arg) {
    const uint32_t shot = blockIdx.x;
    const uint32_t column = threadIdx.x;
    const uint32_t width = arg->width;
    if (shot >= arg->shot_count || width == 0 || width > 3 ||
        width > arg->qubit_count || arg->qubit_count >= 32)
        return;
    if (arg->mask_addr &&
        reinterpret_cast<const uint32_t*>(arg->mask_addr)[shot] == 0)
        return;

    const uint32_t dim = 1u << arg->qubit_count;
    const uint32_t local_dim = 1u << width;
    const uint32_t group_count = dim / local_dim;

    auto state = reinterpret_cast<complex32_t*>(arg->states_addr) +
                 static_cast<uint64_t>(shot) * dim;
    auto matrix = reinterpret_cast<const complex32_t*>(arg->matrix_addr);
    auto scratch = reinterpret_cast<UnitaryTcuScratch*>(__local_mem());

    // Pad the 2^width matrix with zeros to the 8x8 MMA shape.
    for (uint32_t index = column; index < 64; index += 16) {
        const uint32_t row = index / 8;
        const uint32_t col = index % 8;
        complex32_t value = {0.0f, 0.0f};
        if (row < local_dim && col < local_dim)
            value = matrix[row * local_dim + col];
        scratch->unitary_real[index] = fp16_bits(value.real);
        scratch->unitary_imag[index] = fp16_bits(value.imag);
        scratch->unitary_neg_imag[index] = fp16_bits(-value.imag);
    }

    uint32_t sorted_qubits[3] = {};
    uint32_t masks[8] = {};
    for (uint32_t q = 0; q < width; ++q)
        sorted_qubits[q] = arg->qubits[q];
    for (uint32_t q = 1; q < width; ++q)
        for (uint32_t p = q; p > 0 && sorted_qubits[p] < sorted_qubits[p - 1]; --p) {
            const uint32_t tmp = sorted_qubits[p];
            sorted_qubits[p] = sorted_qubits[p - 1];
            sorted_qubits[p - 1] = tmp;
        }
    for (uint32_t local = 0; local < local_dim; ++local)
        for (uint32_t q = 0; q < width; ++q)
            if (local & (1u << q)) masks[local] |= 1u << arg->qubits[q];

    __syncthreads();

    const uint32_t warp_column = (column / 4) * 4;
    tcu::fragment_a a_real, a_imag, a_neg_imag;
    tcu::load_matrix_sync(a_real, scratch->unitary_real, 8);
    tcu::load_matrix_sync(a_imag, scratch->unitary_imag, 8);
    tcu::load_matrix_sync(a_neg_imag, scratch->unitary_neg_imag, 8);
    for (uint32_t group_start = 0; group_start < group_count;
         group_start += 16) {
        const uint32_t group = group_start + column;
        uint32_t base = group;
        if (group < group_count)
            for (uint32_t q = 0; q < width; ++q) {
                const uint32_t lower = (1u << sorted_qubits[q]) - 1u;
                base = (base & lower) | ((base & ~lower) << 1);
            }

        // One lane gathers one column; unused columns and rows are zero padded.
        for (uint32_t row = 0; row < 8; ++row) {
            complex32_t value = {0.0f, 0.0f};
            if (group < group_count && row < local_dim)
                value = state[base | masks[row]];
            scratch->input_real[row * 16 + column] = fp16_bits(value.real);
            scratch->input_imag[row * 16 + column] = fp16_bits(value.imag);
        }
        __syncthreads();

        tcu::fragment_b x_real, x_imag;
        tcu::fragment_acc y_real, y_imag;
        tcu::fill_fragment(y_real, 0.0f);
        tcu::fill_fragment(y_imag, 0.0f);
        tcu::load_matrix_sync(x_real, scratch->input_real + warp_column, 16);
        tcu::load_matrix_sync(x_imag, scratch->input_imag + warp_column, 16);

        // Re(U X) = Ur Xr - Ui Xi; Im(U X) = Ur Xi + Ui Xr.
        tcu::mma_sync(y_real, a_real, x_real, y_real);
        tcu::mma_sync(y_real, a_neg_imag, x_imag, y_real);
        tcu::mma_sync(y_imag, a_real, x_imag, y_imag);
        tcu::mma_sync(y_imag, a_imag, x_real, y_imag);

        tcu::store_matrix_sync(scratch->output_real + warp_column, y_real, 16);
        tcu::store_matrix_sync(scratch->output_imag + warp_column, y_imag, 16);
        __syncthreads();

        if (group < group_count)
            for (uint32_t row = 0; row < local_dim; ++row)
                state[base | masks[row]] = {
                    scratch->output_real[row * 16 + column],
                    scratch->output_imag[row * 16 + column]};
        __syncthreads();
    }
}

#endif // VX_CFG_EXT_TCU_ENABLE
