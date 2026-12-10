#ifndef QUANTUM_SIMULATOR_GATE_TYPES_H
#define QUANTUM_SIMULATOR_GATE_TYPES_H

#include "quantum_types.h"
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

class Gate {
public:
    explicit Gate(std::vector<std::uint32_t> qubits) : qubits_(std::move(qubits)) {}
    virtual ~Gate() = default;
    Gate(const Gate&) = delete;
    Gate& operator=(const Gate&) = delete;

    const std::vector<std::uint32_t>& qubits() const { return qubits_; }
    virtual void apply(state_t& state) const = 0;
    virtual bool is_diagonal() const = 0;
    virtual std::unique_ptr<Gate> clone_with_qubits(
        std::vector<std::uint32_t> qubits) const = 0;

private:
    std::vector<std::uint32_t> qubits_;
};

using gate_ptr = std::unique_ptr<Gate>;
using gate_list_t = std::vector<gate_ptr>;

class U1Gate final : public Gate {
public:
    U1Gate(double lambda, std::uint32_t target);
    double lambda() const { return lambda_; }
    void apply(state_t& state) const override;
    bool is_diagonal() const override { return true; }
    std::unique_ptr<Gate> clone_with_qubits(
        std::vector<std::uint32_t> qubits) const override;
private:
    double lambda_;
};

class U2Gate final : public Gate {
public:
    U2Gate(double phi, double lambda, std::uint32_t target);
    double phi() const { return phi_; }
    double lambda() const { return lambda_; }
    void apply(state_t& state) const override;
    bool is_diagonal() const override { return false; }
    std::unique_ptr<Gate> clone_with_qubits(
        std::vector<std::uint32_t> qubits) const override;
private:
    double phi_;
    double lambda_;
};

class CXGate final : public Gate {
public:
    CXGate(std::uint32_t control, std::uint32_t target);
    void apply(state_t& state) const override;
    bool is_diagonal() const override { return false; }
    std::unique_ptr<Gate> clone_with_qubits(
        std::vector<std::uint32_t> qubits) const override;
};

class UnitaryGate final : public Gate {
public:
    UnitaryGate(unitary_t unitary, std::vector<std::uint32_t> qubits,
                gate_list_t components = {});
    UnitaryGate(state_t diagonal, std::vector<std::uint32_t> qubits,
                gate_list_t components = {});
    void apply(state_t& state) const override;
    bool is_diagonal() const override { return !diagonal_.empty(); }
    std::unique_ptr<Gate> clone_with_qubits(
        std::vector<std::uint32_t> qubits) const override;
    const gate_list_t& components() const { return components_; }
    const unitary_t& unitary() const { return unitary_; }
    const state_t& diagonal() const { return diagonal_; }

private:
    unitary_t unitary_;
    state_t diagonal_;
    gate_list_t components_;
};

#endif
