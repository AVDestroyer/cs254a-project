#pragma once

#include "../../../shared/quantum_types.h"
#include <cstdint>
#include <vector>

void u1_gate(state_t& state, double lambda, std::uint32_t target);
void u2_gate(state_t& state, double phi, double lambda, std::uint32_t target);
void cx_gate(state_t& state, std::uint32_t control, std::uint32_t target);

// Matrix rows/columns use the listed qubit order, with qubits[0] as bit 0.
void unitary_gate(state_t& state, const unitary_t& unitary,
                  const std::vector<std::uint32_t>& qubits);
