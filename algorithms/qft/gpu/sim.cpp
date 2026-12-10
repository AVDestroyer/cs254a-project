#include <vortex2.h>

#include "sim.h"
#include "common.h"
#include "../../../shared/quantum_types.h"

#include <iostream>
#include <string>
#include <stdexcept>
#include <limits>
#include <cmath>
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
}

QftSimulator::QftSimulator(state32_t initial_state, std::mt19937 &rng)
    : starting_state{initial_state}, rng{rng}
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

std::vector<cpu_sim_stats> QftSimulator::run_ideal(
    uint64_t shots, const std::vector<Gate> &gates)
{
    std::vector<cpu_sim_stats> results = {};

    if (shots != 0)
    {
        if (shots > std::numeric_limits<uint32_t>::max())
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
                packed_states[static_cast<std::size_t>(base + i)] =
                    starting_state[static_cast<std::size_t>(i)];
            }
        }

        uint64_t states_addr = 0;
        vortex_check(vx_buffer_address(states_buffer, &states_addr),
                     "vx_buffer_address");

        const uint32_t thread_count = static_cast<uint32_t>(shots);
        const uint32_t grid_size =
            (thread_count + block_size - 1) / block_size;

        auto enqueue_kernel = [&](vx_kernel_h kernel, const auto &args)
        {
            vx_launch_info_t info{};
            info.struct_size = sizeof(info);
            info.kernel = kernel;
            info.args_host = &args;
            info.args_size = sizeof(args);
            info.ndim = 1;
            info.grid_dim[0] = grid_size;
            info.block_dim[0] = block_size;

            vortex_check(vx_enqueue_launch(
                             queue, &info, 0, nullptr, nullptr),
                         "vx_enqueue_launch");
        };

        try
        {
            vortex_check(vx_enqueue_write(
                             queue, states_buffer, 0, packed_states.data(),
                             buffer_bytes, 0, nullptr, nullptr),
                         "vx_enqueue_write");

            constexpr double inv_sqrt2 = 0.7071067811865475244;

            for (const Gate &gate : gates)
            {
                switch (gate.type)
                {
                case GateType::U1:
                {
                    if (gate.params.size() < 1 || gate.args.size() < 1)
                    {
                        throw std::invalid_argument("U1 gate has missing arguments");
                    }
                    if (gate.args[0] >= qubit_count)
                    {
                        throw std::invalid_argument("U1 target qubit is out of range");
                    }

                    const double lambda = gate.params[0];
                    const u1_batch_arg_t args{
                        states_addr,
                        qubit_count,
                        thread_count,
                        gate.args[0],
                        static_cast<float>(std::cos(lambda)),
                        static_cast<float>(std::sin(lambda))};
                    enqueue_kernel(u1_kernel, args);
                    break;
                }
                case GateType::U2:
                {
                    if (gate.params.size() < 2 || gate.args.size() < 1)
                    {
                        throw std::invalid_argument("U2 gate has missing arguments");
                    }
                    if (gate.args[0] >= qubit_count)
                    {
                        throw std::invalid_argument("U2 target qubit is out of range");
                    }

                    const double phi = gate.params[0];
                    const double lambda = gate.params[1];
                    const double phi_plus_lambda = phi + lambda;
                    const u2_batch_arg_t args{
                        states_addr,
                        qubit_count,
                        thread_count,
                        gate.args[0],
                        static_cast<float>(-std::cos(lambda) * inv_sqrt2),
                        static_cast<float>(-std::sin(lambda) * inv_sqrt2),
                        static_cast<float>(std::cos(phi) * inv_sqrt2),
                        static_cast<float>(std::sin(phi) * inv_sqrt2),
                        static_cast<float>(std::cos(phi_plus_lambda) * inv_sqrt2),
                        static_cast<float>(std::sin(phi_plus_lambda) * inv_sqrt2)};
                    enqueue_kernel(u2_kernel, args);
                    break;
                }
                case GateType::CX:
                {
                    if (gate.args.size() < 2)
                    {
                        throw std::invalid_argument("CX gate has missing arguments");
                    }
                    if (gate.args[0] >= qubit_count ||
                        gate.args[1] >= qubit_count ||
                        gate.args[0] == gate.args[1])
                    {
                        throw std::invalid_argument("CX qubits are invalid");
                    }

                    const cx_batch_arg_t args{
                        states_addr, qubit_count, thread_count,
                        gate.args[0], gate.args[1]};
                    enqueue_kernel(cx_kernel, args);
                    break;
                }
                default:
                    throw std::runtime_error("Unrecognized gate type");
                }
            }

            vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                         "vx_queue_finish");

            vortex_check(vx_enqueue_read(
                             queue, packed_states.data(), states_buffer, 0,
                             buffer_bytes, 0, nullptr, nullptr),
                         "vx_enqueue_read");
            vortex_check(vx_queue_finish(queue, VX_TIMEOUT_INFINITE),
                         "vx_queue_finish after state readback");

            state_t sampled_state(static_cast<std::size_t>(state_size));
            for (uint64_t shot = 0; shot < shots; ++shot)
            {
                const uint64_t base = shot * state_size;
                for (uint64_t i = 0; i < state_size; ++i)
                {
                    const auto &amplitude = packed_states[
                        static_cast<std::size_t>(base + i)];
                    sampled_state[static_cast<std::size_t>(i)] = {
                        amplitude.real, amplitude.imag};
                }
                results.push_back({sample_state(sampled_state, rng)});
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
