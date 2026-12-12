#include "common.h"

#if defined(VX_CFG_EXT_TCU_ENABLE) && defined(VX_CFG_TCU_SPARSE_ENABLE)
#define GPU_KERNEL
#include "../../../shared/quantum_types.h"
#include <vx_spawn2.h>
#include <vx_tensor.h>

namespace vt = vortex::tensor;
using tcu = vt::wmma_context<VX_CFG_NUM_THREADS, vt::fp16, vt::fp32, true>;
static_assert(tcu::tileM == 8 && tcu::tileN == 4 && tcu::tileK == 8,
              "unitary_tcu_sparse_batch requires 8x4x8 FP16 tiles");

struct alignas(16) Scratch {
    uint16_t a_real[8 * 4];
    uint16_t a_imag[8 * 4];
    uint16_t a_neg_imag[8 * 4];
    uint16_t input_real[8 * 16];
    uint16_t input_imag[8 * 16];
    float output_real[8 * 16];
    float output_imag[8 * 16];
};

// Packed matrix layout: 32 FP16 real, 32 imag, 32 neg-imag, then
// tcu::meta_stride uint32_t metadata words. One block handles one shot.
__kernel void unitary_tcu_sparse_batch(unitary_tcu_arg_t* __UNIFORM__ arg) {
    const uint32_t shot = blockIdx.x;
    const uint32_t column = threadIdx.x;
    if (shot >= arg->shot_count || arg->width != 3 || arg->qubit_count >= 32)
        return;
    if (arg->mask_addr &&
        reinterpret_cast<const uint32_t*>(arg->mask_addr)[shot] == 0)
        return;

    const uint32_t dim = 1u << arg->qubit_count;
    const uint32_t group_count = dim / 8;
    auto state = reinterpret_cast<complex32_t*>(arg->states_addr) +
                 static_cast<uint64_t>(shot) * dim;
    auto packed = reinterpret_cast<const uint16_t*>(arg->matrix_addr);
    auto metadata = reinterpret_cast<const uint32_t*>(packed + 3 * 32);
    auto scratch = reinterpret_cast<Scratch*>(__local_mem());

    for (uint32_t i = column; i < 32; i += 16) {
        scratch->a_real[i] = packed[i];
        scratch->a_imag[i] = packed[32 + i];
        scratch->a_neg_imag[i] = packed[64 + i];
    }
    __syncthreads();

    uint32_t sorted_qubits[3] = {arg->qubits[0], arg->qubits[1], arg->qubits[2]};
    uint32_t masks[8] = {};
    for (uint32_t q = 1; q < 3; ++q)
        for (uint32_t p = q; p > 0 && sorted_qubits[p] < sorted_qubits[p - 1]; --p) {
            const uint32_t tmp = sorted_qubits[p];
            sorted_qubits[p] = sorted_qubits[p - 1];
            sorted_qubits[p - 1] = tmp;
        }
    for (uint32_t local = 0; local < 8; ++local)
        for (uint32_t q = 0; q < 3; ++q)
            if (local & (1u << q)) masks[local] |= 1u << arg->qubits[q];

    const uint32_t warp_column = (column / 4) * 4;
    tcu::fragment_a a_real, a_imag, a_neg_imag;
    tcu::load_matrix_sync(a_real, scratch->a_real, 4);
    tcu::load_sp_metadata(a_real, metadata);
    tcu::load_matrix_sync(a_imag, scratch->a_imag, 4);
    tcu::load_sp_metadata(a_imag, metadata);
    tcu::load_matrix_sync(a_neg_imag, scratch->a_neg_imag, 4);
    tcu::load_sp_metadata(a_neg_imag, metadata);

    for (uint32_t group_start = 0; group_start < group_count; group_start += 16) {
        const uint32_t group = group_start + column;
        uint32_t base = group;
        if (group < group_count)
            for (uint32_t q = 0; q < 3; ++q) {
                const uint32_t lower = (1u << sorted_qubits[q]) - 1u;
                base = (base & lower) | ((base & ~lower) << 1);
            }

        for (uint32_t row = 0; row < 8; ++row) {
            const complex32_t value = (group < group_count)
                ? state[base | masks[row]] : complex32_t{0.0f, 0.0f};
            const _Float16 real = static_cast<_Float16>(value.real);
            const _Float16 imag = static_cast<_Float16>(value.imag);
            __builtin_memcpy(&scratch->input_real[row * 16 + column], &real, 2);
            __builtin_memcpy(&scratch->input_imag[row * 16 + column], &imag, 2);
        }
        __syncthreads();

        tcu::fragment_b x_real, x_imag;
        tcu::fragment_acc y_real, y_imag;
        tcu::fill_fragment(y_real, 0.0f);
        tcu::fill_fragment(y_imag, 0.0f);
        tcu::load_matrix_sync(x_real, scratch->input_real + warp_column, 16);
        tcu::load_matrix_sync(x_imag, scratch->input_imag + warp_column, 16);
        tcu::mma_sync(y_real, a_real, x_real, y_real);
        tcu::mma_sync(y_real, a_neg_imag, x_imag, y_real);
        tcu::mma_sync(y_imag, a_real, x_imag, y_imag);
        tcu::mma_sync(y_imag, a_imag, x_real, y_imag);
        tcu::store_matrix_sync(scratch->output_real + warp_column, y_real, 16);
        tcu::store_matrix_sync(scratch->output_imag + warp_column, y_imag, 16);
        __syncthreads();

        if (group < group_count)
            for (uint32_t row = 0; row < 8; ++row)
                state[base | masks[row]] = {
                    scratch->output_real[row * 16 + column],
                    scratch->output_imag[row * 16 + column]};
        __syncthreads();
    }
}
#endif // VX_CFG_EXT_TCU_ENABLE && VX_CFG_TCU_SPARSE_ENABLE
