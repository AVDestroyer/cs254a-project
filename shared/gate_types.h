#ifndef QUANTUM_SIMULATOR_GATE_TYPES_H
#define QUANTUM_SIMULATOR_GATE_TYPES_H

#include <cstdint>
#include <vector>

enum GateType {
    U1,
    U2,
    CX,
};

struct Gate {
    GateType type;
    std::vector<double> params; // The parameters (like 0 and pi in u2(0,pi))
    std::vector<uint32_t> args; // The states
};

#endif /*QUANTUM_SIMULATOR_GATE_TYPES_H*/