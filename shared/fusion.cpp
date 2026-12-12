#include "fusion.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {

struct Block {
    std::vector<const Gate*> gates;
    std::vector<std::uint32_t> qubits; // Sorted physical qubit indices.
    bool diagonal = true;

    void append(const Gate& gate) {
        gates.push_back(&gate);
        qubits.insert(qubits.end(), gate.qubits().begin(), gate.qubits().end());
        std::sort(qubits.begin(), qubits.end());
        qubits.erase(std::unique(qubits.begin(), qubits.end()), qubits.end());
        diagonal = diagonal && gate.is_diagonal();
    }
};

std::size_t union_width(const Block& block, const Gate& gate) {
    std::size_t width = block.qubits.size();
    for (const auto qubit : gate.qubits())
        width += !std::binary_search(block.qubits.begin(), block.qubits.end(), qubit);
    return width;
}

gate_ptr compile_block(const Block& block) {
    if (block.qubits.size() >= std::numeric_limits<std::size_t>::digits)
        throw std::invalid_argument("fused gate has too many qubits");
    const std::size_t dimension = std::size_t{1} << block.qubits.size();
    gate_list_t local_gates;
    gate_list_t components;
    local_gates.reserve(block.gates.size());
    components.reserve(block.gates.size());
    for (const Gate* gate : block.gates) {
        std::vector<std::uint32_t> local_qubits;
        local_qubits.reserve(gate->qubits().size());
        for (const auto qubit : gate->qubits()) {
            const auto found = std::lower_bound(block.qubits.begin(),
                                                block.qubits.end(), qubit);
            local_qubits.push_back(static_cast<std::uint32_t>(
                found - block.qubits.begin()));
        }
        local_gates.push_back(gate->clone_with_qubits(std::move(local_qubits)));
        components.push_back(gate->clone_with_qubits(gate->qubits()));
    }

    if (block.diagonal) {
        state_t phases(dimension, {1.0, 0.0});
        for (const auto& gate : local_gates) gate->apply(phases);
        return std::make_unique<UnitaryGate>(std::move(phases), block.qubits,
                                             std::move(components));
    }

    unitary_t matrix(dimension, state_t(dimension, {0.0, 0.0}));
    state_t basis(dimension, {0.0, 0.0});
    for (std::size_t column = 0; column < dimension; ++column) {
        std::fill(basis.begin(), basis.end(), complex_t{0.0, 0.0});
        basis[column] = {1.0, 0.0};
        for (const auto& gate : local_gates) gate->apply(basis);
        for (std::size_t row = 0; row < dimension; ++row)
            matrix[row][column] = basis[row];
    }

    bool diagonal = true;
    state_t phases(dimension);
    for (std::size_t row = 0; row < dimension; ++row) {
        phases[row] = matrix[row][row];
        for (std::size_t column = 0; column < dimension; ++column) {
            if (row != column &&
                (matrix[row][column].real != 0.0 ||
                 matrix[row][column].imag != 0.0))
                diagonal = false;
        }
    }
    if (diagonal)
        return std::make_unique<UnitaryGate>(std::move(phases), block.qubits,
                                             std::move(components));

    return std::make_unique<UnitaryGate>(std::move(matrix), block.qubits,
                                         std::move(components));
}

} // namespace

FusionResult fuse_gates(const gate_list_t& gates,
                        std::uint32_t qubit_count, std::size_t k_max) {
    return fuse_gates(gates, qubit_count, k_max, 0, gates.size());
}

FusionResult fuse_gates(const gate_list_t& gates,
                        std::uint32_t qubit_count, std::size_t k_max,
                        std::size_t first_gate, std::size_t last_gate) {
    if (k_max == 0) throw std::invalid_argument("k_max must be positive");
    if (first_gate > last_gate || last_gate > gates.size())
        throw std::out_of_range("invalid fusion gate range");
    constexpr std::size_t none = std::numeric_limits<std::size_t>::max();
    std::vector<Block> blocks;
    std::vector<std::size_t> last(qubit_count, none);
    std::vector<std::size_t> last_dense(qubit_count, none);
    FusionResult result;
    result.original_to_block.reserve(last_gate - first_gate);

    for (std::size_t gate_index = first_gate;
         gate_index < last_gate; ++gate_index) {
        const auto& gate_ptr = gates[gate_index];
        if (!gate_ptr || gate_ptr->qubits().empty() ||
            dynamic_cast<const UnitaryGate*>(gate_ptr.get()))
            throw std::invalid_argument("fusion requires nonempty primitive gates");
        const Gate& gate = *gate_ptr;
        std::vector<std::uint32_t> unique_qubits = gate.qubits();
        std::sort(unique_qubits.begin(), unique_qubits.end());
        if (std::adjacent_find(unique_qubits.begin(), unique_qubits.end()) !=
                unique_qubits.end() || unique_qubits.back() >= qubit_count)
            throw std::invalid_argument("invalid gate qubit indices");
        if (!gate.is_diagonal() && unique_qubits.size() > k_max)
            throw std::invalid_argument("k_max is smaller than a dense gate");

        std::size_t owner = none;
        bool multiple_owners = false;
        for (const auto qubit : gate.qubits()) {
            if (last[qubit] == none) continue;
            if (owner == none) owner = last[qubit];
            else if (owner != last[qubit]) multiple_owners = true;
        }

        std::size_t selected = none;
        if (owner != none && !multiple_owners &&
            ((blocks[owner].diagonal && gate.is_diagonal()) ||
             union_width(blocks[owner], gate) <= k_max))
            selected = owner;

        if (selected == none && gate.is_diagonal()) {
            std::size_t barrier = none;
            for (const auto qubit : gate.qubits()) {
                if (last_dense[qubit] != none &&
                    (barrier == none || last_dense[qubit] > barrier))
                    barrier = last_dense[qubit];
            }
            for (std::size_t index = blocks.size(); index-- > 0;) {
                if (barrier != none && index <= barrier) break;
                if (blocks[index].diagonal) {
                    selected = index;
                    break;
                }
            }
        }

        if (selected == none) {
            selected = blocks.size();
            blocks.emplace_back();
        }
        blocks[selected].append(gate);
        result.original_to_block.push_back(selected);
        for (const auto qubit : gate.qubits()) {
            if (last[qubit] == none || selected > last[qubit])
                last[qubit] = selected;
            if (!blocks[selected].diagonal)
                last_dense[qubit] = selected;
        }
    }

    result.gates.reserve(blocks.size());
    for (const auto& block : blocks)
        result.gates.push_back(compile_block(block));
    return result;
}
