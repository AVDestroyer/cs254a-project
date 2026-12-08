#include <cstdint>
#include "../../../shared/quantum_types.h"

void u1_gate(state_t& state, double lambda, std::uint32_t target);

void u2_gate(state_t& state, double phi, double lambda, std::uint32_t target);

void cx_gate(state_t& state, std::uint32_t control, std::uint32_t target);