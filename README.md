# QFT simulation

This repository has a C++ CPU simulator and a Vortex GPU simulator for the
10-qubit QFT circuit in `shared/qft_n10.qasm`. The CPU program runs ideal,
noisy, fused, and TQSim benchmarks. The GPU program runs ideal unfused and
fused circuits by default. `--noise` also runs noisy and TQSim simulations.

## Build and run

From the repository root:

```bash
make cpu
./build/cpu_sim
```

Build the Vortex toolchain once, then build and run the GPU program:

```bash
./scripts/setup-vortex.sh
make gpu
./build/gpu_sim
```

The GPU build produces `build/gpu_sim` and `build/kernel.vxbin`. Run the GPU
program from the repository root so it can find the kernel binary. Its
`ideal elapsed time` is host wall time around the Vortex run. The GPU also
reports device cycles and modeled device time, using the maximum per-core
cycle delta across the kernel launches and the configured device clock.
The GPU build enables the Vortex tensor unit in SimX. Dense three-qubit fused
gates use FP16 tensor inputs with FP32 accumulation when at least 16 amplitude
groups are available per shot (`n - k >= 4`). The tensor kernel launches one
block per shot and processes that shot's groups in tiles of 16. Other fused
gates use the scalar kernel.

Run the same one-shot ideal circuit on both backends with a fixed sampling
seed:

```bash
./build/cpu_sim --ideal-only --shots=1 --seed=7
./build/gpu_sim --shots=1 --seed=7
python3 scripts/compare_simulators.py
```

Add `--noise` to the GPU command or comparison script to run noisy and TQSim
benchmarks, both unfused and fused. The host samples errors for each shot.
Shots with no errors run in a GPU batch; masked shots with errors run through
the original gates and noise operations on the CPU. TQSim reuses statevectors
at subcircuit boundaries on the host and batches shots in its final subcircuit.

Both executables accept `--qasm=PATH`, `--shots=N`, and `--seed=N`. The
comparison script also accepts an optional QASM path.

The CPU default remains 32,000 shots and runs the noise and fusion benchmarks;
the GPU default is one ideal shot. Both ideal runs report qubit count, gate
count, shots, elapsed host time, sampled frequencies, and state fidelity.
The CPU fidelity compares its benchmark state to a separately applied CPU
reference. The GPU fidelity compares its final statevector to that same CPU
reference. The GPU uses float amplitudes, so a small numerical difference is
expected.

Both programs load the original QASM gates. The CPU fused benchmarks call
`fuse_gates` with `k_max = 3` before their simulation timers start. Fusion
creates `UnitaryGate` objects and an original-to-block mapping in memory.
The fused noisy run uses the fused unitary when no error occurs in its block;
otherwise it replays the original gates with errors at their gate sites.
The CPU TQSim benchmarks plan subcircuits from the original gate sequence.

Fusion may move diagonal gates between blocks. The fused noisy run follows
that reordered sequence, so its noise trajectories need not match the
original noisy circuit exactly.

## Source layout

- `algorithms/qft/cpu/`: CPU gates, noise, and benchmarks.
- `algorithms/qft/gpu/gate_kernel.cpp`: the Vortex U1, U2, CX, and fused-unitary kernels.
- `algorithms/qft/gpu/unitary_tcu_kernel.cpp`: dense fused-unitary tensor kernel.
- `algorithms/qft/gpu/main.cpp` and `sim.cpp`: GPU host program and launcher.
- `shared/`: QASM loader, gate types, fusion, and statevector types.
- `circuits/`: normalized QASMBench circuits and per-circuit fusion reports.
- `tqsim/`: CPU subcircuit and shot-count planner.
- `scripts/compare_simulators.py`: CPU and GPU ideal and noisy comparisons.
