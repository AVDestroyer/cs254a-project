#!/usr/bin/env python3
"""Run from the repo root: python3 scripts/compare_simulators.py"""

import re
import subprocess
import sys

cpu_output = subprocess.check_output(["./build/cpu_sim"], text=True)
gpu_output = subprocess.check_output("./build/gpu_sim", text=True)

labels = [
    "ideal elapsed time",
    "noisy elapsed time",
    "tqsim noisy elapsed time",
    "noisy average fidelity",
    "tqsim noisy average fidelity",
]

for label in labels:
    pattern = rf"^{label}: (.+)$"
    cpu_value = re.search(pattern, cpu_output, re.MULTILINE).group(1)
    gpu_value = re.search(pattern, gpu_output, re.MULTILINE).group(1)
    print(f"{label}: CPU {cpu_value}, GPU {gpu_value}")
