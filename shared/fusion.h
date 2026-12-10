#pragma once

#include "gate_types.h"
#include <cstddef>
#include <cstdint>
#include <vector>

struct FusionResult {
    gate_list_t gates;
    std::vector<std::size_t> original_to_block; // Relative to first_gate.
};

// Fuse primitive gates in memory. k_max bounds non-diagonal block width;
// diagonal blocks may span more qubits. For each fused gate, matrix bit i
// corresponds to qubits()[i].
FusionResult fuse_gates(const gate_list_t& gates,
                        std::uint32_t qubit_count, std::size_t k_max);

// Fuse only [first_gate, last_gate), for TQSim subcircuit boundaries.
FusionResult fuse_gates(const gate_list_t& gates,
                        std::uint32_t qubit_count, std::size_t k_max,
                        std::size_t first_gate, std::size_t last_gate);
