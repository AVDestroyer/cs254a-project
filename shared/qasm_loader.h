#pragma once

#include "gate_types.h"
#include <cstdint>
#include <string>

struct QasmCircuit {
    std::uint32_t qubits = 0;
    gate_list_t gates;
};

// Load an OpenQASM 2 circuit containing primitive u1/u2/cx calls.
QasmCircuit load_qasm(const std::string& path);
