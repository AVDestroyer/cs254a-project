#!/usr/bin/env python3
"""Run the same ideal QASM circuit and shot count on CPU and GPU."""

import re
import subprocess
import sys

shots = 1
seed = 7
qasm = sys.argv[1] if len(sys.argv) > 1 else "shared/qft_n10.qasm"
options = [f"--shots={shots}", f"--seed={seed}", f"--qasm={qasm}"]
cpu_output = subprocess.check_output(
    ["./build/cpu_sim", "--ideal-only", *options], text=True
)
gpu_output = subprocess.check_output(["./build/gpu_sim", *options], text=True)


def value(output, label):
    return re.search(rf"^{re.escape(label)}: (.+)$", output, re.MULTILINE).group(1)


for label in ("circuit path", "circuit qubits", "gate count", "shots"):
    cpu_value = value(cpu_output, label)
    gpu_value = value(gpu_output, label)
    print(f"{label}: CPU {cpu_value}, GPU {gpu_value}")

print(f"CPU ideal elapsed time (host): {value(cpu_output, 'ideal elapsed time')}")
print(f"GPU ideal elapsed time (SimX host): {value(gpu_output, 'ideal elapsed time')}")
print(f"GPU ideal device cycles: {value(gpu_output, 'ideal device cycles')}")
print(
    f"GPU ideal modeled device time: {value(gpu_output, 'ideal modeled device time')}"
)
print(f"CPU ideal state fidelity: {value(cpu_output, 'ideal state fidelity')}")
print(f"GPU ideal state fidelity: {value(gpu_output, 'ideal state fidelity')}")
