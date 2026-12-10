# QFT simulation

This repository has a C++ CPU simulator and a Vortex GPU prototype for the
10-qubit QFT circuit. The CPU program runs ideal, noisy, and TQSim simulations.
The GPU program currently runs the ideal circuit with one GPU thread per shot.
Each thread applies the gates to its own statevector.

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

The GPU build produces `build/gpu_sim` and `build/kernel.vxbin`. Run the program
from the repository root so it can find the kernel binary. Its current
`ideal elapsed time` is host wall time around the Vortex run; it is not
modeled device time. The GPU program does not yet run the CPU noise or TQSim
paths.

## Source layout

- `algorithms/qft/cpu/`: CPU gate implementations, noise, and benchmarks.
- `algorithms/qft/gpu/gate_kernel.cpp`: the only current Vortex kernel source.
- `algorithms/qft/gpu/main.cpp` and `sim.cpp`: GPU host program and launcher.
- `shared/`: circuit gate types and statevector types.
- `tqsim/`: CPU subcircuit and shot-count planner.
- `scripts/setup-vortex.sh`: Vortex toolchain setup.
