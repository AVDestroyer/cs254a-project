import numpy as np
from qiskit import QuantumCircuit
from qiskit.quantum_info import Statevector

qc = QuantumCircuit.from_qasm_file("qft_n10.txt")
expected = Statevector.from_instruction(qc).data  # little-endian, complex128

re, im = np.loadtxt("/tmp/cpu-sim-state", unpack=True)
actual = re + 1j * im

print("Max abs error:", np.max(np.abs(actual - expected)))
# print(expected)