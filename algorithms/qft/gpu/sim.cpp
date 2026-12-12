#include <vortex2.h>
#include <VX_types.h>

#include "sim.h"
#include "common.h"
#include "../../../shared/quantum_types.h"
#include "../cpu/noise.h"

#include <iostream>
#include <algorithm>
#include <string>
#include <stdexcept>
#include <limits>
#include <cmath>
#include <iterator>
#include <utility>
#include <cstring>
#ifdef VX_CFG_TCU_SPARSE_ENABLE
#include <tensor_cfg.h>
#endif
namespace
{
    void vortex_check(vx_result_t result, const char *operation)
    {
        if (result != VX_SUCCESS)
        {
            throw std::runtime_error(
                std::string(operation) + " failed: " +
                vx_result_string(result));
        }
    }

#ifdef VX_CFG_TCU_SPARSE_ENABLE
    namespace tensor = vortex::tensor;
    using sparse_config = tensor::wmma_config_t<
        VX_CFG_NUM_THREADS, tensor::fp16, tensor::fp32>;
    static_assert(sparse_config::tileM == 8 && sparse_config::tileK == 8,
                  "sparse unitary packing requires 8x8 FP16 tiles");

    uint16_t fp16_bits(float value)
    {
        const _Float16 half = static_cast<_Float16>(value);
        uint16_t bits;
        std::memcpy(&bits, &half, sizeof(bits));
        return bits;
    }

    // Vortex's sparse metadata layout for one 8x8 FP16 tile.
    std::vector<uint32_t> pack_sparse_metadata(const uint8_t masks[16])
    {
        constexpr uint32_t threads = VX_CFG_NUM_THREADS;
        constexpr uint32_t ratio = sparse_config::rtl_i_ratio;
        constexpr uint32_t row_bits = sparse_config::tcK * 2 * ratio;
        constexpr uint32_t half_k_steps = sparse_config::k_steps / 2;
        constexpr uint32_t depth = sparse_config::m_steps * half_k_steps;
        constexpr uint32_t cols_per_load =
            threads >= depth ? threads / depth : 1;
        constexpr uint32_t banks_per_store =
            threads < depth ? threads : depth;
        constexpr uint32_t stores_per_col =
            (depth + threads - 1) / threads;
        constexpr uint32_t elements_per_step =
            sparse_config::tileK / half_k_steps;
        std::vector<uint32_t> metadata(
            sparse_config::num_meta_loads * threads, 0);

        for (uint32_t sm = 0; sm < sparse_config::m_steps; ++sm)
            for (uint32_t sk = 0; sk < half_k_steps; ++sk)
            {
                const uint32_t sram_row = sm * half_k_steps + sk;
                for (uint32_t i = 0; i < sparse_config::tcM; ++i)
                {
                    const uint32_t row = sm * sparse_config::tcM + i;
                    for (uint32_t e = 0; e < elements_per_step; ++e)
                    {
                        const uint32_t col = sk * elements_per_step + e;
                        if (!(masks[row * 2 + col / 4] &
                              (1u << (col % 4))))
                            continue;
                        const uint32_t k_reg = e / (2 * ratio);
                        const uint32_t pos = e % (2 * ratio);
                        const uint32_t bit = pos < ratio
                            ? k_reg * ratio + pos
                            : (sparse_config::tcK + k_reg) * ratio +
                                  (pos - ratio);
                        const uint32_t block_bit = i * row_bits + bit;
                        const uint32_t word = block_bit / 32;
                        const uint32_t store_in_col =
                            sram_row / banks_per_store;
                        const uint32_t thread_in_store =
                            sram_row % banks_per_store;
                        const uint32_t flat_store =
                            word * stores_per_col + store_in_col;
                        const uint32_t load = flat_store / cols_per_load;
                        const uint32_t store_in_load =
                            flat_store % cols_per_load;
                        const uint32_t index = load * threads +
                            store_in_load * banks_per_store +
                            thread_in_store;
                        metadata[index] |= 1u << (block_bit % 32);
                    }
                }
            }
        return metadata;
    }
#endif
}

QftSimulator::QftSimulator(state_t initial_state, std::mt19937 &rng)
    : starting_state{std::move(initial_state)}, rng{rng}
{
    if (starting_state.empty())
    {
        throw std::invalid_argument("initial state must be nonempty");
    }

    state_size = static_cast<uint64_t>(starting_state.size());
    if ((state_size & (state_size - 1)) != 0)
    {
        throw std::invalid_argument(
            "initial state size must be a power of two");
    }

    for (uint64_t size = state_size; size > 1; size >>= 1)
    {
        ++qubit_count;
    }

    if (state_size >
        std::numeric_limits<uint64_t>::max() / sizeof(complex32_t))
    {
        throw std::length_error("initial state buffer size overflows");
    }

    try
    {
        vortex_check(vx_device_open(0, &dev), "vx_device_open");
        vortex_check(vx_device_query(dev, VX_CAPS_CLOCK_RATE,
                                     &device_clock_mhz_),
                     "query device clock");
        uint64_t threads_per_warp = 0;
        uint64_t warps_per_core = 0;
        vortex_check(
            vx_device_query(dev, VX_CAPS_NUM_THREADS, &threads_per_warp),
            "query threads per warp");
        vortex_check(
            vx_device_query(dev, VX_CAPS_NUM_WARPS, &warps_per_core),
            "query warps per core");

        if (threads_per_warp == 0 || warps_per_core == 0)
        {
            throw std::runtime_error("Vortex reported an invalid thread configuration");
        }
        if (threads_per_warp >
            std::numeric_limits<uint32_t>::max() / warps_per_core)
        {
            throw std::length_error("Vortex block size exceeds uint32_t");
        }

        this->block_size = static_cast<uint32_t>(threads_per_warp * warps_per_core);
        vx_queue_info_t queue_info{};
        queue_info.struct_size = sizeof(queue_info);
        queue_info.priority = VX_QUEUE_PRIORITY_NORMAL;
        queue_info.flags = 0;
        vortex_check(vx_queue_create(dev, &queue_info, &queue),
                     "vx_queue_create");

        vortex_check(
            vx_module_load_file(dev, "build/kernel.vxbin", &module),
            "vx_module_load_file");

        vortex_check(vx_module_get_kernel(module, "u1_batch", &u1_kernel),
                     "vx_module_get_kernel u1_batch");
        vortex_check(vx_module_get_kernel(module, "u2_batch", &u2_kernel),
                     "vx_module_get_kernel u2_batch");
        vortex_check(vx_module_get_kernel(module, "cx_batch", &cx_kernel),
                     "vx_module_get_kernel cx_batch");
        vortex_check(vx_module_get_kernel(module, "unitary_batch", &unitary_kernel),
                     "vx_module_get_kernel unitary_batch");
        uint64_t isa_flags = 0;
        vortex_check(vx_device_query(dev, VX_CAPS_ISA_FLAGS, &isa_flags),
                     "query device ISA");
        if (isa_flags & VX_ISA_EXT_TCU)
        {
            vortex_check(vx_module_get_kernel(module, "unitary_tcu_batch",
                                              &unitary_tcu_kernel),
                         "vx_module_get_kernel unitary_tcu_batch");
#ifdef VX_CFG_TCU_SPARSE_ENABLE
            vortex_check(vx_module_get_kernel(module, "unitary_tcu_sparse_batch",
                                              &unitary_tcu_sparse_kernel),
                         "vx_module_get_kernel unitary_tcu_sparse_batch");
#endif
        }

        states_buffer_capacity_bytes = state_size * sizeof(complex32_t);
        vortex_check(
            vx_buffer_create(dev, states_buffer_capacity_bytes,
                             VX_MEM_READ_WRITE, &states_buffer),
            "vx_buffer_create");
    }
    catch (...)
    {
        if (states_buffer != nullptr)
            vx_buffer_release(states_buffer);
        if (unitary_tcu_sparse_kernel != nullptr)
            vx_kernel_release(unitary_tcu_sparse_kernel);
        if (unitary_tcu_kernel != nullptr)
            vx_kernel_release(unitary_tcu_kernel);
        if (unitary_kernel != nullptr)
            vx_kernel_release(unitary_kernel);
        if (cx_kernel != nullptr)
            vx_kernel_release(cx_kernel);
        if (u2_kernel != nullptr)
            vx_kernel_release(u2_kernel);
        if (u1_kernel != nullptr)
            vx_kernel_release(u1_kernel);
        if (module != nullptr)
            vx_module_release(module);
        if (queue != nullptr)
            vx_queue_release(queue);
        if (dev != nullptr)
            vx_device_release(dev);
        throw;
    }
}

void vortex_cleanup_check(vx_result_t result, const char *operation) noexcept
{
    if (result != VX_SUCCESS)
    {
        std::cerr << operation << " failed: "
                  << vx_result_string(result) << '\n';
    }
}

QftSimulator::~QftSimulator()
{
    if (queue != nullptr)
    {
        vortex_cleanup_check(
            vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
            "vx_queue_finish");
    }

    if (states_buffer != nullptr)
    {
        vortex_cleanup_check(vx_buffer_release(states_buffer),
                             "vx_buffer_release");
    }
    for (const auto& prepared : prepared_unitaries)
    {
        if (prepared.sparse_buffer != nullptr)
            vortex_cleanup_check(vx_buffer_release(prepared.sparse_buffer),
                                 "vx_buffer_release sparse unitary");
        vortex_cleanup_check(vx_buffer_release(prepared.buffer),
                             "vx_buffer_release unitary");
    }
    if (unitary_tcu_sparse_kernel != nullptr)
    {
        vortex_cleanup_check(vx_kernel_release(unitary_tcu_sparse_kernel),
                             "vx_kernel_release unitary_tcu_sparse_batch");
    }
    if (unitary_tcu_kernel != nullptr)
    {
        vortex_cleanup_check(vx_kernel_release(unitary_tcu_kernel),
                             "vx_kernel_release unitary_tcu_batch");
    }
    if (unitary_kernel != nullptr)
    {
        vortex_cleanup_check(vx_kernel_release(unitary_kernel),
                             "vx_kernel_release unitary_batch");
    }
    if (cx_kernel != nullptr)
    {
        vortex_cleanup_check(vx_kernel_release(cx_kernel),
                             "vx_kernel_release cx_batch");
    }
    if (u2_kernel != nullptr)
    {
        vortex_cleanup_check(vx_kernel_release(u2_kernel),
                             "vx_kernel_release u2_batch");
    }
    if (u1_kernel != nullptr)
    {
        vortex_cleanup_check(vx_kernel_release(u1_kernel),
                             "vx_kernel_release u1_batch");
    }
    if (module != nullptr)
    {
        vortex_cleanup_check(vx_module_release(module),
                             "vx_module_release");
    }
    if (queue != nullptr)
    {
        vortex_cleanup_check(vx_queue_release(queue),
                             "vx_queue_release");
    }
    if (dev != nullptr)
    {
        vortex_cleanup_check(vx_device_release(dev),
                             "vx_device_release");
    }
}

void QftSimulator::clear_prepared_unitaries()
{
    for (const auto& prepared : prepared_unitaries)
    {
        if (prepared.sparse_buffer != nullptr)
            vortex_check(vx_buffer_release(prepared.sparse_buffer),
                         "vx_buffer_release sparse unitary");
        vortex_check(vx_buffer_release(prepared.buffer),
                     "vx_buffer_release unitary");
    }
    prepared_unitaries.clear();
}

void QftSimulator::prepare_unitaries(const gate_list_t& gates)
{
    bool uploaded = false;
    for (const auto& gate : gates)
    {
        if (!gate)
            throw std::invalid_argument("null gate in circuit");
        const auto* fused = dynamic_cast<const UnitaryGate*>(gate.get());
        if (!fused) continue;
        bool prepared_already = false;
        for (const auto& prepared : prepared_unitaries)
            if (prepared.gate == gate.get()) prepared_already = true;
        if (prepared_already) continue;

        const auto& qubits = fused->qubits();
        if (qubits.empty() || qubits.size() > 32 ||
            (!fused->is_diagonal() && qubits.size() > 3))
            throw std::invalid_argument("unsupported fused gate width");
        for (const auto q : qubits)
            if (q >= qubit_count)
                throw std::invalid_argument("fused gate qubit is invalid");

        const std::size_t dim = std::size_t{1} << qubits.size();
        PreparedUnitary prepared{};
        prepared.gate = gate.get();
        if (fused->is_diagonal())
        {
            if (fused->diagonal().size() != dim)
                throw std::invalid_argument("fused diagonal size mismatch");
            prepared.data.reserve(dim);
            for (const auto& value : fused->diagonal())
                prepared.data.push_back({static_cast<float>(value.real),
                                         static_cast<float>(value.imag)});
        }
        else
        {
            if (fused->unitary().size() != dim)
                throw std::invalid_argument("fused matrix size mismatch");
            prepared.data.reserve(dim * dim);
            for (const auto& row : fused->unitary())
            {
                if (row.size() != dim)
                    throw std::invalid_argument("fused matrix row size mismatch");
                for (const auto& value : row)
                    prepared.data.push_back({static_cast<float>(value.real),
                                             static_cast<float>(value.imag)});
            }
        }

        if (!fused->is_diagonal() && qubits.size() == 2)
        {
            prepared.sparse_two_qubit = true;
            for (std::size_t row = 0; row < 4; ++row)
            {
                unsigned nonzeros = 0;
                for (std::size_t col = 0; col < 4; ++col)
                {
                    const auto& value = prepared.data[row * 4 + col];
                    if (std::abs(value.real) > 1e-12f ||
                        std::abs(value.imag) > 1e-12f)
                        ++nonzeros;
                }
                if (nonzeros > 2)
                    prepared.sparse_two_qubit = false;
            }
        }

#ifdef VX_CFG_TCU_SPARSE_ENABLE
        if (!fused->is_diagonal() && qubits.size() == 3 &&
            qubit_count >= 7 && block_size == lanes_per_shot &&
            unitary_tcu_sparse_kernel != nullptr)
        {
            bool sparse = true;
            for (std::size_t row = 0; row < 8; ++row)
                for (std::size_t group = 0; group < 2; ++group)
                {
                    unsigned nonzeros = 0;
                    for (std::size_t col = group * 4; col < group * 4 + 4;
                         ++col)
                    {
                        const auto& value = prepared.data[row * 8 + col];
                        if ((fp16_bits(value.real) & 0x7fff) != 0 ||
                            (fp16_bits(value.imag) & 0x7fff) != 0)
                            ++nonzeros;
                    }
                    if (nonzeros > 2) sparse = false;
                }

            if (sparse)
            {
                uint8_t masks[16] = {};
                uint16_t packed[3 * 32] = {};
                for (std::size_t row = 0; row < 8; ++row)
                    for (std::size_t group = 0; group < 2; ++group)
                    {
                        uint32_t positions[2] = {
                            static_cast<uint32_t>(group * 4),
                            static_cast<uint32_t>(group * 4 + 1)};
                        uint32_t found = 0;
                        for (uint32_t col = group * 4;
                             col < group * 4 + 4; ++col)
                        {
                            const auto& value = prepared.data[row * 8 + col];
                            if ((fp16_bits(value.real) & 0x7fff) != 0 ||
                                (fp16_bits(value.imag) & 0x7fff) != 0)
                                positions[found++] = col;
                        }
                        if (found == 1)
                            positions[1] = positions[0] == group * 4
                                ? group * 4 + 1 : group * 4;
                        if (positions[0] > positions[1])
                            std::swap(positions[0], positions[1]);
                        for (uint32_t slot = 0; slot < 2; ++slot)
                        {
                            const uint32_t col = positions[slot];
                            const auto& value = prepared.data[row * 8 + col];
                            const std::size_t index = row * 4 + group * 2 + slot;
                            packed[index] = fp16_bits(value.real);
                            packed[32 + index] = fp16_bits(value.imag);
                            packed[64 + index] = fp16_bits(-value.imag);
                            masks[row * 2 + group] |=
                                1u << (col - group * 4);
                        }
                    }
                const auto metadata = pack_sparse_metadata(masks);
                prepared.sparse_data.resize(
                    sizeof(packed) + metadata.size() * sizeof(uint32_t));
                std::memcpy(prepared.sparse_data.data(), packed, sizeof(packed));
                std::memcpy(prepared.sparse_data.data() + sizeof(packed),
                            metadata.data(),
                            metadata.size() * sizeof(uint32_t));
            }
        }
#endif

        vortex_check(vx_buffer_create(dev,
                                      prepared.data.size() * sizeof(complex32_t),
                                      VX_MEM_READ_WRITE, &prepared.buffer),
                     "vx_buffer_create unitary");
        prepared_unitaries.push_back(std::move(prepared));
        auto& stored = prepared_unitaries.back();
        vortex_check(vx_buffer_address(stored.buffer, &stored.address),
                     "vx_buffer_address unitary");
        vortex_check(vx_enqueue_write(queue, stored.buffer, 0,
                                      stored.data.data(),
                                      stored.data.size() * sizeof(complex32_t),
                                      0, nullptr, nullptr),
                     "vx_enqueue_write unitary");
        if (!stored.sparse_data.empty())
        {
            vortex_check(vx_buffer_create(dev, stored.sparse_data.size(),
                                          VX_MEM_READ, &stored.sparse_buffer),
                         "vx_buffer_create sparse unitary");
            vortex_check(vx_buffer_address(stored.sparse_buffer,
                                           &stored.sparse_address),
                         "vx_buffer_address sparse unitary");
            vortex_check(vx_enqueue_write(queue, stored.sparse_buffer, 0,
                                          stored.sparse_data.data(),
                                          stored.sparse_data.size(),
                                          0, nullptr, nullptr),
                         "vx_enqueue_write sparse unitary");
        }
        uploaded = true;
    }
    if (uploaded)
        vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                     "vx_queue_finish after unitary upload");
}

void QftSimulator::enqueue_gate(const Gate& gate, uint64_t states_addr,
                                uint32_t thread_count, uint32_t grid_size,
                                uint64_t mask_addr)
{
    vx_launch_info_t info{};
    info.struct_size = sizeof(info);
    info.ndim = 1;
    info.grid_dim[0] = grid_size;
    info.block_dim[0] = block_size;

    const auto& qubits = gate.qubits();
    if (const auto* u1 = dynamic_cast<const U1Gate*>(&gate))
    {
        if (qubits.size() != 1 || qubits[0] >= qubit_count)
            throw std::invalid_argument("U1 target qubit is invalid");
        const double lambda = u1->lambda();
        const u1_batch_arg_t args{
            states_addr, mask_addr, qubit_count, thread_count, qubits[0],
            static_cast<float>(std::cos(lambda)),
            static_cast<float>(std::sin(lambda))};
        info.kernel = u1_kernel;
        info.args_host = &args;
        info.args_size = sizeof(args);
        vortex_check(vx_enqueue_launch(queue, &info, 0, nullptr, nullptr),
                     "vx_enqueue_launch U1");
    }
    else if (const auto* u2 = dynamic_cast<const U2Gate*>(&gate))
    {
        if (qubits.size() != 1 || qubits[0] >= qubit_count)
            throw std::invalid_argument("U2 target qubit is invalid");
        constexpr double inv_sqrt2 = 0.7071067811865475244;
        const double phi = u2->phi();
        const double lambda = u2->lambda();
        const double phi_plus_lambda = phi + lambda;
        const u2_batch_arg_t args{
            states_addr, mask_addr, qubit_count, thread_count, qubits[0],
            static_cast<float>(-std::cos(lambda) * inv_sqrt2),
            static_cast<float>(-std::sin(lambda) * inv_sqrt2),
            static_cast<float>(std::cos(phi) * inv_sqrt2),
            static_cast<float>(std::sin(phi) * inv_sqrt2),
            static_cast<float>(std::cos(phi_plus_lambda) * inv_sqrt2),
            static_cast<float>(std::sin(phi_plus_lambda) * inv_sqrt2)};
        info.kernel = u2_kernel;
        info.args_host = &args;
        info.args_size = sizeof(args);
        vortex_check(vx_enqueue_launch(queue, &info, 0, nullptr, nullptr),
                     "vx_enqueue_launch U2");
    }
    else if (dynamic_cast<const CXGate*>(&gate))
    {
        if (qubits.size() != 2 || qubits[0] >= qubit_count ||
            qubits[1] >= qubit_count || qubits[0] == qubits[1])
            throw std::invalid_argument("CX qubits are invalid");
        const cx_batch_arg_t args{
            states_addr, mask_addr, qubit_count, thread_count, qubits[0], qubits[1]};
        info.kernel = cx_kernel;
        info.args_host = &args;
        info.args_size = sizeof(args);
        vortex_check(vx_enqueue_launch(queue, &info, 0, nullptr, nullptr),
                     "vx_enqueue_launch CX");
    }
    else if (const auto* fused = dynamic_cast<const UnitaryGate*>(&gate))
    {
        const PreparedUnitary* prepared_gate = nullptr;
        for (const auto& prepared : prepared_unitaries)
            if (prepared.gate == &gate)
                prepared_gate = &prepared;
        if (prepared_gate == nullptr)
            throw std::invalid_argument("fused gate was not uploaded");
        const uint64_t matrix_addr = prepared_gate->address;
        const uint32_t width = static_cast<uint32_t>(fused->qubits().size());
        if (!fused->is_diagonal() && width == 3 &&
            qubit_count >= width + 4 &&
            unitary_tcu_kernel != nullptr && block_size == lanes_per_shot)
        {
            unitary_tcu_arg_t args{};
            args.states_addr = states_addr;
            args.mask_addr = mask_addr;
            const bool sparse_mma =
                prepared_gate->sparse_address != 0 &&
                unitary_tcu_sparse_kernel != nullptr;
            args.matrix_addr = sparse_mma
                ? prepared_gate->sparse_address : matrix_addr;
            args.qubit_count = qubit_count;
            args.shot_count = thread_count;
            args.width = width;
            for (uint32_t i = 0; i < width; ++i)
                args.qubits[i] = fused->qubits()[i];
            info.grid_dim[0] = thread_count;
            info.block_dim[0] = lanes_per_shot;
            info.kernel = sparse_mma
                ? unitary_tcu_sparse_kernel : unitary_tcu_kernel;
            info.args_host = &args;
            info.args_size = sizeof(args);
            vortex_check(vx_enqueue_launch(queue, &info, 0, nullptr, nullptr),
                         "vx_enqueue_launch Unitary TCU");
            return;
        }
        unitary_batch_arg_t args{};
        args.states_addr = states_addr;
        args.mask_addr = mask_addr;
        args.matrix_addr = matrix_addr;
        args.qubit_count = qubit_count;
        args.thread_count = thread_count;
        args.width = width;
        args.diagonal = fused->is_diagonal();
        args.sparse = prepared_gate->sparse_two_qubit;
        for (uint32_t i = 0; i < args.width; ++i)
            args.qubits[i] = fused->qubits()[i];
        info.kernel = unitary_kernel;
        info.args_host = &args;
        info.args_size = sizeof(args);
        vortex_check(vx_enqueue_launch(queue, &info, 0, nullptr, nullptr),
                     "vx_enqueue_launch Unitary");
    }
    else
    {
        throw std::invalid_argument(
            "GPU simulation supports only U1, U2, CX, and fused unitary gates");
    }
}

std::vector<cpu_sim_stats> QftSimulator::run_ideal(
    uint64_t shots, const gate_list_t &gates)
{
    std::vector<cpu_sim_stats> results = {};
    last_device_cycles_ = 0;
    clear_prepared_unitaries();

    if (shots != 0)
    {
        if (shots > std::numeric_limits<uint32_t>::max() / lanes_per_shot)
        {
            throw std::invalid_argument("shot count exceeds kernel thread_count");
        }
        results.reserve(static_cast<std::size_t>(shots));
        if (block_size == 0)
        {
            throw std::logic_error("kernel block size must be nonzero");
        }
        if (shots > std::numeric_limits<uint64_t>::max() / state_size)
        {
            throw std::length_error("batched state size overflows");
        }

        const uint64_t total_amplitudes = shots * state_size;
        if (total_amplitudes >
            std::numeric_limits<uint64_t>::max() / sizeof(complex32_t))
        {
            throw std::length_error("batched state buffer size overflows");
        }

        const uint64_t buffer_bytes =
            total_amplitudes * sizeof(complex32_t);
        if (total_amplitudes >
            std::numeric_limits<std::size_t>::max())
        {
            throw std::length_error("batched state exceeds host addressable size");
        }

        if (buffer_bytes > states_buffer_capacity_bytes)
        {
            if (states_buffer != nullptr)
            {
                vortex_check(vx_buffer_release(states_buffer),
                             "vx_buffer_release");
                states_buffer = nullptr;
                states_buffer_capacity_bytes = 0;
            }

            vortex_check(vx_buffer_create(
                             dev, buffer_bytes, VX_MEM_READ_WRITE,
                             &states_buffer),
                         "vx_buffer_create");
            states_buffer_capacity_bytes = buffer_bytes;
        }

        std::vector<complex32_t> packed_states(
            static_cast<std::size_t>(total_amplitudes));
        for (uint64_t shot = 0; shot < shots; ++shot)
        {
            const uint64_t base = shot * state_size;
            for (uint64_t i = 0; i < state_size; ++i)
            {
                const auto &amplitude = starting_state[static_cast<std::size_t>(i)];
                packed_states[static_cast<std::size_t>(base + i)] = {
                    static_cast<float>(amplitude.real),
                    static_cast<float>(amplitude.imag)};
            }
        }

        uint64_t states_addr = 0;
        vortex_check(vx_buffer_address(states_buffer, &states_addr),
                     "vx_buffer_address");

        const uint32_t thread_count = static_cast<uint32_t>(shots);
        const uint32_t grid_size = static_cast<uint32_t>(
            (shots * lanes_per_shot + block_size - 1) / block_size);

        try
        {
            vortex_check(vx_enqueue_write(
                             queue, states_buffer, 0, packed_states.data(),
                             buffer_bytes, 0, nullptr, nullptr),
                         "vx_enqueue_write");
            vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                         "vx_queue_finish after state upload");
            prepare_unitaries(gates);

            uint64_t num_cores = 0;
            vortex_check(vx_device_query(dev, VX_CAPS_NUM_CORES, &num_cores),
                         "query core count");
            std::vector<uint64_t> cycles_before(num_cores);
            for (uint32_t core = 0; core < num_cores; ++core)
                vortex_check(vx_device_mpm_query(
                                 dev, VX_DCR_MPM_CLASS_BASE, VX_CSR_MCYCLE,
                                 core, &cycles_before[core]),
                             "query start cycles");

            for (const auto& gate_ptr : gates)
            {
                if (!gate_ptr)
                    throw std::invalid_argument("null gate in circuit");
                enqueue_gate(*gate_ptr, states_addr, thread_count, grid_size);
            }

            vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                         "vx_queue_finish");

            for (uint32_t core = 0; core < num_cores; ++core)
            {
                uint64_t cycles_after = 0;
                vortex_check(vx_device_mpm_query(
                                 dev, VX_DCR_MPM_CLASS_BASE, VX_CSR_MCYCLE,
                                 core, &cycles_after),
                             "query end cycles");
                if (cycles_after < cycles_before[core])
                    throw std::runtime_error("device cycle counter decreased");
                last_device_cycles_ = std::max(
                    last_device_cycles_, cycles_after - cycles_before[core]);
            }

            vortex_check(vx_enqueue_read(
                             queue, packed_states.data(), states_buffer, 0,
                             buffer_bytes, 0, nullptr, nullptr),
                         "vx_enqueue_read");
            vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                         "vx_queue_finish after state readback");

            for (uint64_t shot = 0; shot < shots; ++shot)
            {
                state_t sampled_state(static_cast<std::size_t>(state_size));
                const uint64_t base = shot * state_size;
                for (uint64_t i = 0; i < state_size; ++i)
                {
                    const auto &amplitude = packed_states[
                        static_cast<std::size_t>(base + i)];
                    sampled_state[static_cast<std::size_t>(i)] = {
                        amplitude.real, amplitude.imag};
                }
                const auto outcome = sample_state(sampled_state, rng);
                results.push_back({outcome, std::move(sampled_state)});
            }

        }
        catch (...)
        {
            vortex_cleanup_check(
                vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                "vx_queue_finish after run_ideal failure");
            throw;
        }
    }

    return results;
}

namespace {
int sample_error(const Gate& gate, std::mt19937& rng)
{
    if (dynamic_cast<const U1Gate*>(&gate) ||
        dynamic_cast<const U2Gate*>(&gate))
        return noise::sample_depolarizing_1q(noise::single_error_rate, rng);
    if (dynamic_cast<const CXGate*>(&gate))
        return noise::sample_depolarizing_2q(noise::two_error_rate, rng);
    throw std::invalid_argument("noise requires an unfused primitive gate");
}

void apply_error(const Gate& gate, state_t& state, int code)
{
    if (code == 0) return;
    if (dynamic_cast<const CXGate*>(&gate))
        noise::apply_depolarizing_2q(state, code,
                                     gate.qubits()[0], gate.qubits()[1]);
    else
        noise::apply_depolarizing_1q(state, code, gate.qubits()[0]);
}

void sample_gate_errors(const Gate& gate, std::mt19937& rng,
                        std::vector<int>& errors)
{
    errors.clear();
    if (const auto* fused = dynamic_cast<const UnitaryGate*>(&gate))
    {
        if (fused->components().empty())
            throw std::invalid_argument("fused gate has no primitive noise sites");
        for (const auto& component : fused->components())
            errors.push_back(sample_error(*component, rng));
    }
    else
        errors.push_back(sample_error(gate, rng));
}

void apply_sampled_gate(const Gate& gate, state_t& state,
                        const std::vector<int>& errors)
{
    if (const auto* fused = dynamic_cast<const UnitaryGate*>(&gate))
    {
        bool has_error = false;
        for (const int code : errors) has_error |= code != 0;
        if (!has_error)
        {
            fused->apply(state);
            return;
        }
        for (std::size_t i = 0; i < fused->components().size(); ++i)
        {
            const Gate& component = *fused->components()[i];
            component.apply(state);
            apply_error(component, state, errors[i]);
        }
    }
    else
    {
        gate.apply(state);
        apply_error(gate, state, errors[0]);
    }
}

} // namespace

void QftSimulator::run_noisy_gate_range(state_t& state,
                                        const gate_list_t& gates,
                                        std::size_t first, std::size_t last)
{
    if (first > last || last > gates.size())
        throw std::out_of_range("invalid gate range");
    if (state.size() != state_size)
        throw std::invalid_argument("state size does not match simulator");
    if (first == last) return;

    std::vector<std::vector<int>> errors(last - first);
    bool has_error = false;
    for (std::size_t i = first; i < last; ++i)
    {
        if (!gates[i])
            throw std::invalid_argument("null gate in circuit");
        sample_gate_errors(*gates[i], rng, errors[i - first]);
        for (const int code : errors[i - first]) has_error |= code != 0;
    }
    if (has_error)
    {
        for (std::size_t i = first; i < last; ++i)
        {
            apply_sampled_gate(*gates[i], state, errors[i - first]);
        }
        return;
    }

    const uint64_t buffer_bytes = state_size * sizeof(complex32_t);
    std::vector<complex32_t> packed(static_cast<std::size_t>(state_size));
    for (std::size_t i = 0; i < packed.size(); ++i)
        packed[i] = {static_cast<float>(state[i].real),
                     static_cast<float>(state[i].imag)};

    uint64_t states_addr = 0;
    vortex_check(vx_buffer_address(states_buffer, &states_addr),
                 "vx_buffer_address");
    try
    {
        vortex_check(vx_enqueue_write(queue, states_buffer, 0, packed.data(),
                                      buffer_bytes, 0, nullptr, nullptr),
                     "vx_enqueue_write");
        vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                     "vx_queue_finish after state upload");
        prepare_unitaries(gates);

        uint64_t num_cores = 0;
        vortex_check(vx_device_query(dev, VX_CAPS_NUM_CORES, &num_cores),
                     "query core count");
        std::vector<uint64_t> cycles_before(num_cores);
        for (uint32_t core = 0; core < num_cores; ++core)
            vortex_check(vx_device_mpm_query(
                             dev, VX_DCR_MPM_CLASS_BASE, VX_CSR_MCYCLE,
                             core, &cycles_before[core]),
                         "query start cycles");

        for (std::size_t i = first; i < last; ++i)
        {
            const Gate& gate = *gates[i];
            enqueue_gate(gate, states_addr, 1, 1);
        }

        vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                     "vx_queue_finish after gates");
        uint64_t range_cycles = 0;
        for (uint32_t core = 0; core < num_cores; ++core)
        {
            uint64_t cycles_after = 0;
            vortex_check(vx_device_mpm_query(
                             dev, VX_DCR_MPM_CLASS_BASE, VX_CSR_MCYCLE,
                             core, &cycles_after),
                         "query end cycles");
            if (cycles_after < cycles_before[core])
                throw std::runtime_error("device cycle counter decreased");
            range_cycles = std::max(range_cycles,
                                    cycles_after - cycles_before[core]);
        }
        if (range_cycles >
            std::numeric_limits<uint64_t>::max() - last_device_cycles_)
            throw std::overflow_error("device cycle count overflow");
        last_device_cycles_ += range_cycles;

        vortex_check(vx_enqueue_read(queue, packed.data(), states_buffer, 0,
                                     buffer_bytes, 0, nullptr, nullptr),
                     "vx_enqueue_read");
        vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                     "vx_queue_finish after state readback");
        for (std::size_t i = 0; i < packed.size(); ++i)
            state[i] = {packed[i].real, packed[i].imag};
    }
    catch (...)
    {
        vortex_cleanup_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                             "vx_queue_finish after noisy run failure");
        throw;
    }
}

std::vector<cpu_sim_stats> QftSimulator::run_noisy(
    uint64_t shots, const gate_list_t& gates)
{
    last_device_cycles_ = 0;
    clear_prepared_unitaries();
    return run_noisy_batch(shots, gates, 0, gates.size(), starting_state);
}

std::vector<cpu_sim_stats> QftSimulator::run_noisy_batch(
    uint64_t shots, const gate_list_t& gates,
    std::size_t first, std::size_t last, const state_t& input)
{
    if (first > last || last > gates.size())
        throw std::out_of_range("invalid gate range");
    if (input.size() != state_size)
        throw std::invalid_argument("state size does not match simulator");
    if (shots == 0) return {};
    if (shots > std::numeric_limits<uint32_t>::max() / lanes_per_shot ||
        shots > std::numeric_limits<std::size_t>::max() / state_size ||
        shots > std::numeric_limits<uint64_t>::max() /
                    (state_size * sizeof(complex32_t)))
        throw std::length_error("batched noisy states exceed supported size");

    std::vector<cpu_sim_stats> results(static_cast<std::size_t>(shots));
    std::vector<std::mt19937> measurement_rngs(static_cast<std::size_t>(shots));
    std::vector<uint32_t> active(static_cast<std::size_t>(shots), 1);
    std::vector<std::vector<int>> errors(last - first);
    uint64_t gpu_shots = 0;

    for (uint64_t shot = 0; shot < shots; ++shot)
    {
        bool has_error = false;
        for (std::size_t i = first; i < last; ++i)
        {
            if (!gates[i])
                throw std::invalid_argument("null gate in circuit");
            sample_gate_errors(*gates[i], rng, errors[i - first]);
            for (const int code : errors[i - first]) has_error |= code != 0;
        }

        if (has_error)
        {
            active[static_cast<std::size_t>(shot)] = 0;
            state_t state = input;
            for (std::size_t i = first; i < last; ++i)
            {
                apply_sampled_gate(*gates[i], state, errors[i - first]);
            }
            const auto outcome = sample_state(state, rng);
            results[static_cast<std::size_t>(shot)] =
                {outcome, std::move(state)};
        }
        else
        {
            ++gpu_shots;
            measurement_rngs[static_cast<std::size_t>(shot)] = rng;
            // Consume the measurement draw in shot order. Its saved RNG
            // state will be used on the GPU state after readback.
            sample_state(input, rng);
        }
    }

    if (gpu_shots == 0) return results;

    const uint64_t total_amplitudes = shots * state_size;
    const uint64_t buffer_bytes = total_amplitudes * sizeof(complex32_t);
    if (buffer_bytes > states_buffer_capacity_bytes)
    {
        vortex_check(vx_buffer_release(states_buffer), "vx_buffer_release");
        states_buffer = nullptr;
        states_buffer_capacity_bytes = 0;
        vortex_check(vx_buffer_create(dev, buffer_bytes, VX_MEM_READ_WRITE,
                                      &states_buffer), "vx_buffer_create");
        states_buffer_capacity_bytes = buffer_bytes;
    }

    std::vector<complex32_t> packed_states(
        static_cast<std::size_t>(total_amplitudes));
    for (uint64_t shot = 0; shot < shots; ++shot)
    {
        if (active[static_cast<std::size_t>(shot)] == 0) continue;
        const uint64_t base = shot * state_size;
        for (uint64_t i = 0; i < state_size; ++i)
        {
            const auto& amplitude = input[static_cast<std::size_t>(i)];
            packed_states[static_cast<std::size_t>(base + i)] =
                {static_cast<float>(amplitude.real),
                 static_cast<float>(amplitude.imag)};
        }
    }

    vx_buffer_h mask_buffer = nullptr;
    try
    {
        vortex_check(vx_buffer_create(dev, shots * sizeof(uint32_t),
                                      VX_MEM_READ_WRITE, &mask_buffer),
                     "vx_buffer_create mask");
        uint64_t states_addr = 0;
        uint64_t mask_addr = 0;
        vortex_check(vx_buffer_address(states_buffer, &states_addr),
                     "vx_buffer_address states");
        vortex_check(vx_buffer_address(mask_buffer, &mask_addr),
                     "vx_buffer_address mask");
        vortex_check(vx_enqueue_write(queue, states_buffer, 0,
                                      packed_states.data(), buffer_bytes,
                                      0, nullptr, nullptr),
                     "vx_enqueue_write states");
        vortex_check(vx_enqueue_write(queue, mask_buffer, 0, active.data(),
                                      shots * sizeof(uint32_t),
                                      0, nullptr, nullptr),
                     "vx_enqueue_write mask");
        vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                     "vx_queue_finish after state upload");
        prepare_unitaries(gates);

        uint64_t num_cores = 0;
        vortex_check(vx_device_query(dev, VX_CAPS_NUM_CORES, &num_cores),
                     "query core count");
        std::vector<uint64_t> cycles_before(num_cores);
        for (uint32_t core = 0; core < num_cores; ++core)
            vortex_check(vx_device_mpm_query(
                             dev, VX_DCR_MPM_CLASS_BASE, VX_CSR_MCYCLE,
                             core, &cycles_before[core]),
                         "query start cycles");

        const uint32_t thread_count = static_cast<uint32_t>(shots);
        const uint32_t grid_size = static_cast<uint32_t>(
            (shots * lanes_per_shot + block_size - 1) / block_size);
        for (std::size_t i = first; i < last; ++i)
            enqueue_gate(*gates[i], states_addr, thread_count, grid_size,
                         mask_addr);

        vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                     "vx_queue_finish after gates");
        uint64_t range_cycles = 0;
        for (uint32_t core = 0; core < num_cores; ++core)
        {
            uint64_t cycles_after = 0;
            vortex_check(vx_device_mpm_query(
                             dev, VX_DCR_MPM_CLASS_BASE, VX_CSR_MCYCLE,
                             core, &cycles_after),
                         "query end cycles");
            if (cycles_after < cycles_before[core])
                throw std::runtime_error("device cycle counter decreased");
            range_cycles = std::max(range_cycles,
                                    cycles_after - cycles_before[core]);
        }
        if (range_cycles >
            std::numeric_limits<uint64_t>::max() - last_device_cycles_)
            throw std::overflow_error("device cycle count overflow");
        last_device_cycles_ += range_cycles;

        vortex_check(vx_enqueue_read(queue, packed_states.data(),
                                     states_buffer, 0, buffer_bytes,
                                     0, nullptr, nullptr),
                     "vx_enqueue_read states");
        vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                     "vx_queue_finish after state readback");
        for (uint64_t shot = 0; shot < shots; ++shot)
        {
            if (active[static_cast<std::size_t>(shot)] == 0) continue;
            state_t state(static_cast<std::size_t>(state_size));
            const uint64_t base = shot * state_size;
            for (uint64_t i = 0; i < state_size; ++i)
            {
                const auto& amplitude =
                    packed_states[static_cast<std::size_t>(base + i)];
                state[static_cast<std::size_t>(i)] =
                    {amplitude.real, amplitude.imag};
            }
            const auto outcome = sample_state(
                state, measurement_rngs[static_cast<std::size_t>(shot)]);
            results[static_cast<std::size_t>(shot)] =
                {outcome, std::move(state)};
        }
        vortex_check(vx_buffer_release(mask_buffer), "vx_buffer_release mask");
    }
    catch (...)
    {
        vortex_cleanup_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                             "vx_queue_finish after noisy run failure");
        if (mask_buffer != nullptr)
            vortex_cleanup_check(vx_buffer_release(mask_buffer),
                                 "vx_buffer_release mask");
        throw;
    }

    return results;
}

std::vector<cpu_sim_stats> QftSimulator::simulate_subcircuits(
    const std::vector<SubcircuitConfig>& subcircuits,
    const gate_list_t& gates,
    const std::vector<FusionResult>* fused_subcircuits,
    const state_t& input,
    std::size_t depth, std::size_t first_gate)
{
    const auto& subcircuit = subcircuits[depth];
    const std::size_t next_gate = first_gate + subcircuit.gate_count;
    if (depth + 1 == subcircuits.size())
    {
        if (fused_subcircuits)
        {
            const auto& fused_gates = (*fused_subcircuits)[depth].gates;
            return run_noisy_batch(subcircuit.shot_count, fused_gates,
                                   0, fused_gates.size(), input);
        }
        return run_noisy_batch(subcircuit.shot_count, gates,
                               first_gate, next_gate, input);
    }

    std::vector<cpu_sim_stats> results;
    for (uint64_t branch = 0; branch < subcircuit.shot_count; ++branch)
    {
        state_t state = input;
        if (fused_subcircuits)
        {
            const auto& fused_gates = (*fused_subcircuits)[depth].gates;
            run_noisy_gate_range(state, fused_gates, 0, fused_gates.size());
        }
        else
            run_noisy_gate_range(state, gates, first_gate, next_gate);
        auto descendants = simulate_subcircuits(
            subcircuits, gates, fused_subcircuits,
            state, depth + 1, next_gate);
        results.insert(results.end(),
                       std::make_move_iterator(descendants.begin()),
                       std::make_move_iterator(descendants.end()));
    }
    return results;
}

std::vector<cpu_sim_stats> QftSimulator::run_noisy_tqsim(
    const std::vector<SubcircuitConfig>& subcircuits,
    const gate_list_t& gates)
{
    last_device_cycles_ = 0;
    clear_prepared_unitaries();
    if (subcircuits.empty()) return {};
    std::size_t total_gates = 0;
    for (const auto& subcircuit : subcircuits)
    {
        if (subcircuit.gate_count > gates.size() - total_gates)
            throw std::invalid_argument("TQSim partition exceeds circuit length");
        total_gates += subcircuit.gate_count;
    }
    if (total_gates != gates.size())
        throw std::invalid_argument("TQSim partition omits gates");
    return simulate_subcircuits(subcircuits, gates, nullptr,
                                starting_state, 0, 0);
}

std::vector<cpu_sim_stats> QftSimulator::run_noisy_tqsim_fused(
    const std::vector<SubcircuitConfig>& subcircuits,
    const gate_list_t& gates,
    const std::vector<FusionResult>& fused_subcircuits)
{
    last_device_cycles_ = 0;
    clear_prepared_unitaries();
    if (subcircuits.size() != fused_subcircuits.size())
        throw std::invalid_argument("fused TQSim subcircuit count mismatch");
    if (subcircuits.empty()) return {};
    std::size_t total_gates = 0;
    for (const auto& subcircuit : subcircuits)
    {
        if (subcircuit.gate_count > gates.size() - total_gates)
            throw std::invalid_argument("TQSim partition exceeds circuit length");
        total_gates += subcircuit.gate_count;
    }
    if (total_gates != gates.size())
        throw std::invalid_argument("TQSim partition omits gates");
    return simulate_subcircuits(subcircuits, gates, &fused_subcircuits,
                                starting_state, 0, 0);
}
