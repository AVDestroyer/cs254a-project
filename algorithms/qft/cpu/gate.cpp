#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include "gate.h"
#include "../../../shared/quantum_types.h"
#include "../../../shared/gate_types.h"
#include <stdexcept>


void u1_gate(state_t& state, double lambda, std::uint32_t target) {
    const std::size_t n = state.size();
    const std::size_t mask = std::size_t{1} << target;
    const std::size_t step = mask << 1;

    const double c = std::cos(lambda);
    const double s = std::sin(lambda);

    for (std::size_t base = 0; base < n; base += step) {
        for (std::size_t offset = 0; offset < mask; ++offset) {
            complex_t& a1 = state[base + offset + mask];
            const double re = a1.real * c - a1.imag * s;
            const double im = a1.real * s + a1.imag * c;
            a1.real = re;
            a1.imag = im;
        }
    }
}

void u2_gate(state_t& state, double phi, double lambda, std::uint32_t target) {
    const std::size_t n = state.size();
    const std::size_t mask = std::size_t{1} << target;
    const std::size_t step = mask << 1;

    const double inv_sqrt2 = 1.0 / std::sqrt(2.0);
    const double m01_re = -std::cos(lambda) * inv_sqrt2;
    const double m01_im = -std::sin(lambda) * inv_sqrt2;
    const double m10_re =  std::cos(phi) * inv_sqrt2;
    const double m10_im =  std::sin(phi) * inv_sqrt2;
    const double m11_re =  std::cos(phi + lambda) * inv_sqrt2;
    const double m11_im =  std::sin(phi + lambda) * inv_sqrt2;

    for (std::size_t base = 0; base < n; base += step) {
        for (std::size_t offset = 0; offset < mask; ++offset) {
            const std::size_t i0 = base + offset;
            const std::size_t i1 = i0 + mask;

            const complex_t a0 = state[i0];
            const complex_t a1 = state[i1];

            state[i0] = {
                inv_sqrt2 * a0.real + (m01_re * a1.real - m01_im * a1.imag),
                inv_sqrt2 * a0.imag + (m01_re * a1.imag + m01_im * a1.real)
            };
            state[i1] = {
                (m10_re * a0.real - m10_im * a0.imag) + (m11_re * a1.real - m11_im * a1.imag),
                (m10_re * a0.imag + m10_im * a0.real) + (m11_re * a1.imag + m11_im * a1.real)
            };
        }
    }
}

void cx_gate(state_t& state, std::uint32_t control, std::uint32_t target) {
    const std::size_t n = state.size();
    const std::size_t ctrl_mask = std::size_t{1} << control;
    const std::size_t targ_mask = std::size_t{1} << target;
    const std::size_t step = targ_mask << 1;

    for (std::size_t base = 0; base < n; base += step) {
        for (std::size_t offset = 0; offset < targ_mask; ++offset) {
            const std::size_t i0 = base + offset;
            if (i0 & ctrl_mask) {
                std::swap(state[i0], state[i0 + targ_mask]);
            }
        }
    }
}

void unitary_gate(state_t& state, const unitary_t& unitary,
                  const std::vector<std::uint32_t>& qubits) {
    const std::size_t dimension = std::size_t{1} << qubits.size();
    std::size_t mask = 0;
    for (std::uint32_t qubit : qubits) {
        mask |= std::size_t{1} << qubit;
    }

    std::vector<std::size_t> offsets(dimension, 0);
    for (std::size_t local = 0; local < dimension; ++local) {
        for (std::size_t bit = 0; bit < qubits.size(); ++bit) {
            offsets[local] |= ((local >> bit) & 1) << qubits[bit];
        }
    }

    state_t input(dimension), output(dimension);
    for (std::size_t base = 0; base < state.size(); ++base) {
        if (base & mask) continue;
        for (std::size_t column = 0; column < dimension; ++column) {
            input[column] = state[base | offsets[column]];
        }
        for (std::size_t row = 0; row < dimension; ++row) {
            complex_t sum{0.0, 0.0};
            for (std::size_t column = 0; column < dimension; ++column) {
                const auto& u = unitary[row][column];
                const auto& a = input[column];
                sum.real += u.real * a.real - u.imag * a.imag;
                sum.imag += u.real * a.imag + u.imag * a.real;
            }
            output[row] = sum;
        }
        for (std::size_t row = 0; row < dimension; ++row) {
            state[base | offsets[row]] = output[row];
        }
    }
}

namespace {
void diagonal_gate(state_t& state, const state_t& diagonal,
                   const std::vector<std::uint32_t>& qubits) {
    std::size_t mask = 0;
    for (const auto qubit : qubits) {
        mask |= std::size_t{1} << qubit;
    }
    for (std::size_t index = 0; index < state.size(); ++index) {
        std::size_t local = 0;
        for (std::size_t bit = 0; bit < qubits.size(); ++bit)
            local |= ((index >> qubits[bit]) & 1) << bit;
        const auto amplitude = state[index];
        const auto phase = diagonal[local];
        state[index] = {
            phase.real * amplitude.real - phase.imag * amplitude.imag,
            phase.real * amplitude.imag + phase.imag * amplitude.real
        };
    }
}
} // namespace

U1Gate::U1Gate(double lambda, std::uint32_t target)
    : Gate({target}), lambda_(lambda) {}
void U1Gate::apply(state_t& state) const {
    u1_gate(state, lambda_, qubits()[0]);
}
std::unique_ptr<Gate> U1Gate::clone_with_qubits(
    std::vector<std::uint32_t> qubits) const {
    if (qubits.size() != 1) throw std::invalid_argument("U1 requires one qubit");
    return std::make_unique<U1Gate>(lambda_, qubits[0]);
}

U2Gate::U2Gate(double phi, double lambda, std::uint32_t target)
    : Gate({target}), phi_(phi), lambda_(lambda) {}
void U2Gate::apply(state_t& state) const {
    u2_gate(state, phi_, lambda_, qubits()[0]);
}
std::unique_ptr<Gate> U2Gate::clone_with_qubits(
    std::vector<std::uint32_t> qubits) const {
    if (qubits.size() != 1) throw std::invalid_argument("U2 requires one qubit");
    return std::make_unique<U2Gate>(phi_, lambda_, qubits[0]);
}

CXGate::CXGate(std::uint32_t control, std::uint32_t target)
    : Gate({control, target}) {}
void CXGate::apply(state_t& state) const {
    cx_gate(state, qubits()[0], qubits()[1]);
}
std::unique_ptr<Gate> CXGate::clone_with_qubits(
    std::vector<std::uint32_t> qubits) const {
    if (qubits.size() != 2) throw std::invalid_argument("CX requires two qubits");
    return std::make_unique<CXGate>(qubits[0], qubits[1]);
}

UnitaryGate::UnitaryGate(unitary_t unitary,
                         std::vector<std::uint32_t> qubits,
                         gate_list_t components)
    : Gate(std::move(qubits)), unitary_(std::move(unitary)),
      components_(std::move(components)) {}
UnitaryGate::UnitaryGate(state_t diagonal,
                         std::vector<std::uint32_t> qubits,
                         gate_list_t components)
    : Gate(std::move(qubits)), diagonal_(std::move(diagonal)),
      components_(std::move(components)) {}
void UnitaryGate::apply(state_t& state) const {
    if (!diagonal_.empty()) diagonal_gate(state, diagonal_, qubits());
    else unitary_gate(state, unitary_, qubits());
}
std::unique_ptr<Gate> UnitaryGate::clone_with_qubits(
    std::vector<std::uint32_t> mapped_qubits) const {
    if (mapped_qubits.size() != qubits().size())
        throw std::invalid_argument("unitary qubit count cannot change");
    gate_list_t mapped_components;
    mapped_components.reserve(components_.size());
    for (const auto& component : components_) {
        std::vector<std::uint32_t> targets;
        for (const auto qubit : component->qubits()) {
            const auto found = std::find(qubits().begin(), qubits().end(), qubit);
            if (found == qubits().end())
                throw std::invalid_argument("component qubit outside unitary");
            targets.push_back(mapped_qubits[found - qubits().begin()]);
        }
        mapped_components.push_back(component->clone_with_qubits(std::move(targets)));
    }
    if (!diagonal_.empty())
        return std::make_unique<UnitaryGate>(diagonal_, std::move(mapped_qubits),
                                             std::move(mapped_components));
    return std::make_unique<UnitaryGate>(unitary_, std::move(mapped_qubits),
                                         std::move(mapped_components));
}
