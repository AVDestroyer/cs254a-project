import numpy as np
from pathlib import Path
from qiskit import QuantumCircuit
from qiskit.quantum_info import Statevector

qasm_path = Path(__file__).resolve().parents[1] / "algorithms/qft/shared/qft_n10.qasm"
qc = QuantumCircuit.from_qasm_file(str(qasm_path))
expected = Statevector.from_instruction(qc).data  # little-endian, complex128

re, im = np.loadtxt("/tmp/cpu-sim-state", unpack=True)
actual = re + 1j * im
print("Max abs error:", np.max(np.abs(actual - expected)))
