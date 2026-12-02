#include "reference.h"

#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::invalid_argument("usage: qft-batch-cpu QUBITS BATCH");
        const uint32_t qubits = parse_uint32(argv[1]);
        const uint32_t batch_size = parse_uint32(argv[2]);
        if (qubits < 1u || qubits > 20u || batch_size == 0u)
            throw std::invalid_argument("invalid QFT batch size");
        const qft_batch_t initial = make_qft_batch(qubits, batch_size);
        qft_batch_t expected;
        const double ms = benchmark_qft_batch_cpu(initial, qubits, expected);
        std::cout << std::fixed << std::setprecision(9)
                  << "QFT CPU batch: " << qubits << " qubits x " << batch_size
                  << " states\nCPU median execution time: " << ms << " ms\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
