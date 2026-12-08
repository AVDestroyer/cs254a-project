#ifndef QUANTUM_SIMULATOR_QUANTUM_TYPES_H
#define QUANTUM_SIMULATOR_QUANTUM_TYPES_H

#include <vector>
struct complex_t {
    double real;
    double imag;
};
using state_t = std::vector<complex_t>;
#endif /* QUANTUM_SIMULATOR_QUANTUM_TYPES_H */