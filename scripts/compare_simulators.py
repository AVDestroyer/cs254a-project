#!/usr/bin/env python3
"""Run matching QASM simulations on CPU and GPU from the repo root."""

import re
import subprocess
import sys

args = sys.argv[1:]
run_noise = "--noise" in args
qasm = next((arg for arg in args if not arg.startswith("--")), "circuits/qft_n10.qasm")
shots = next((arg for arg in args if arg.startswith("--shots=")), "--shots=1")
seed = next((arg for arg in args if arg.startswith("--seed=")), "--seed=7")
options = [f"--qasm={qasm}", shots, seed]
cpu_output = subprocess.check_output(
    ["./build/cpu_sim", *options],
    text=True,
)
gpu_output = subprocess.check_output(
    ["./build/gpu_sim", *(["--noise"] if run_noise else []), *options],
    text=True,
)


def value(output, label):
    return re.search(rf"^{re.escape(label)}: (.+)$", output, re.MULTILINE).group(1)


for label in ("circuit path", "circuit qubits", "gate count", "shots"):
    print(f"{label}: CPU {value(cpu_output, label)}, GPU {value(gpu_output, label)}")

for label in ("ideal", "ideal_fused", "noisy", "noisy_fused",
              "tqsim noisy", "tqsim noisy_fused"):
    if label not in ("ideal", "ideal_fused") and not run_noise:
        break
    print(f"CPU {label} elapsed time (host): {value(cpu_output, label + ' elapsed time')}")
    print(f"GPU {label} elapsed time (SimX host): {value(gpu_output, label + ' elapsed time')}")
    print(f"GPU {label} device cycles: {value(gpu_output, label + ' device cycles')}")
    print(f"GPU {label} modeled device time: {value(gpu_output, label + ' modeled device time')}")
    fidelity_label = label + " state fidelity" if label.startswith("ideal") else label + " average fidelity"
    if label != "ideal_fused":
        print(f"CPU {fidelity_label}: {value(cpu_output, fidelity_label)}")
    print(f"GPU {fidelity_label}: {value(gpu_output, fidelity_label)}")
