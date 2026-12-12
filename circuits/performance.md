# QASMBench one-shot performance

Ideal simulation, `--shots=1 --seed=7`, `k_max=3`. The CPU values are medians
of five runs of this repository's CPU simulator. GPU device cycles are from one
SimX run per circuit with 16 cores, four warps per core, four lanes per warp,
and tensor support enabled. Modeled GPU time uses the reported 400 MHz device
clock. GPU device timing excludes state and matrix upload, state readback, and
sampling. CPU timing covers `run_ideal` and includes sampling. Host SimX wall
time is not a modeled GPU latency.

| Circuit | CPU ideal / fused (µs) | GPU ideal cycles (ms) | GPU fused cycles (ms) | Fusion effect on GPU | MMA blocks |
|---|---:|---:|---:|---:|---:|
| QAOA, 6 qubits | 28.9 / 12.2 | 560,323 (1.401) | 157,499 (0.394) | 3.56× faster | 0 |
| QPE, 9 qubits | 49.1 / 77.8 | 716,199 (1.790) | 893,330 (2.233) | 1.25× slower | 0 |
| Adder, 10 qubits | 96.2 / 303.0 | 1,367,590 (3.419) | 3,291,316 (8.228) | 2.41× slower | 2 |
| Ising, 10 qubits | 230.0 / 236.4 | 3,564,315 (8.911) | 2,694,192 (6.735) | 1.32× faster | 0 |

All GPU runs completed, printed ideal and fused state fidelity as `1`, and
sampled the same outcome between those two modes with the fixed seed. The
printed fidelity has limited precision. The normalized QASM was separately
compared with QASMBench's transpiled source up to global phase, and CPU fusion
was compared with the normalized statevector.

## Findings

- Fusion reduces launch count and device cycles for QAOA and Ising. QAOA goes
  from 386 primitive gates to 24 fused blocks; Ising goes from 415 to 55.
- QPE fusion increases GPU cycles by 25% and CPU time by about 59%. Adder
  fusion increases GPU cycles by 141% and CPU time by about 215%. General
  dense matrix application can cost more than the primitive gates it replaces.
  The adder's two three-qubit MMA blocks warrant a scalar-versus-MMA comparison
  before treating tensor dispatch as beneficial for that circuit.
- One-shot modeled GPU time is slower than CPU time for all four circuits. Even
  fused GPU time is roughly 27–32× the fused CPU time. This is a latency result;
  it does not measure throughput from parallel noisy trajectories. Repeating
  identical ideal shots on the GPU would not represent the best ideal-simulator
  algorithm, which can evolve one statevector and sample it many times.

Example commands from the repository root:

```bash
./build/cpu_sim --qasm=circuits/qaoa_n6.qasm --shots=1 --seed=7
./build/gpu_sim --qasm=circuits/qaoa_n6.qasm --shots=1 --seed=7
```
