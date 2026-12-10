# QFT statevector simulation on Vortex

This repository studies one quantum circuit: the quantum Fourier transform
(QFT). It has a matched C++ CPU reference and manually written Vortex GPU
kernels. The single-state path supports unfused gates, fused QFT stages, and
stochastic depolarizing noise. The batch path compares three ways to run the
same fused QFT on several distinct input states.

Vortex SimX simulates a GPU. **Modeled device time** is simulated GPU cycles
divided by the configured GPU clock; it is not time measured on a physical
GPU. SimX wall time is how long the host computer spends running the
simulator. Keep those numbers separate when comparing CPU and GPU results.

## Build and run

Run the gate-level CPU simulator from the repository root:

```bash
make cpu
./build/cpu_sim
```

`main()` reads `shared/qft_n10.qasm` once and passes the original gates to
each benchmark. The fused benchmarks call `fuse_gates` with `k_max = 3` before
their simulation timers start. Fusion creates `UnitaryGate` objects and an
original-to-block mapping in memory; it writes no QASM or matrix files. The
simulator reports separate `ideal`, `ideal_fused`, `noisy`, and `noisy_fused`
results. In the fused noisy run, a block with no sampled errors uses its
unitary; otherwise it replays its original gates and applies errors at their
sites. The simulator also reports `tqsim noisy` and `tqsim noisy_fused`.
Both use a shot plan made from the original gates. The fused TQSim benchmark
compiles each planned gate range separately, preserving the state reuse
boundaries. Planning and fusion happen before the simulation timers start.

Fusion may move diagonal gates between blocks. The fused noisy run follows
that reordered gate sequence, so its noise trajectories need not match the
original noisy circuit exactly.

Build the Vortex toolchain once:

```bash
./scripts/setup-vortex.sh
```

Run a single-state QFT and its CPU reference:

```bash
make qft-single-cpu-run QFT_QUBITS=10
make qft-single-simx QFT_QUBITS=10 QFT_BLOCK=16 QFT_WORK=4 QFT_FUSED=1
```

The GPU program times the matched CPU reference itself and checks the final
statevector. Set `QFT_FUSED=0` for one launch per H, controlled phase, and
final SWAP. With `QFT_FUSED=1`, each H and its following controlled phases
become one stage launch. The stage uses a precomputed phase table; the final
SWAPs remain separate. The older `qft-simx` and `qft-cpu-run` commands are
aliases for this single-state path.

Run a batch of four distinct 10-qubit input states:

```bash
make qft-batch-cpu-run QFT_QUBITS=10 QFT_BATCH_SIZE=4
make qft-batch-serial-simx QFT_QUBITS=10 QFT_BATCH_SIZE=4 QFT_BLOCK=16 QFT_WORK=4
make qft-batch-manual-simx QFT_QUBITS=10 QFT_BATCH_SIZE=4 QFT_BLOCK=16 QFT_WORK=4
make qft-batch-ell-simx QFT_QUBITS=10 QFT_BATCH_SIZE=4 QFT_BLOCK=16 QFT_WORK=4
```

All three batch methods apply **fused QFT stages**. They differ in how they
handle the batch:

| Method   | Device work                                                                         | Data layout                                                            |
| -------- | ----------------------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| `serial` | Repeat the fused single-state launches for each input.                              | One statevector per run.                                               |
| `manual` | One batched stage kernel per QFT target and one batched SWAP kernel per final swap. | Amplitude index, then contiguous batch index.                          |
| `ell`    | Apply each fused stage or SWAP as a two-slot ELL sparse matrix to the whole batch.  | Same amplitude-major batch layout; input and output buffers alternate. |

`serial` is the repeated-run baseline, so its launch count grows with batch
size. `manual` and `ell` launch once per stage or swap regardless of batch
size. The ELL operators are currently built directly from the fused QFT
formula. Decision-diagram-to-ELL compilation is a later experiment; it is
not part of these measurements.

Each `BATCH_JSON` result compares all batch members against the same C++ CPU
batch and reports total modeled device time for the full batch. Compare this
with the CPU time for the same number of states. Dividing by batch size gives
effective time per state, not the latency of one isolated QFT run. The report
also separates host packing, operator construction/upload, and SimX wall time
from modeled kernel cycles.

## Single-state noise

Noise is opt-in on the single-state path:

```bash
make qft-single-simx QFT_QUBITS=10 QFT_FUSED=1 \
  NOISE_OPTS='--noise1=0.02 --noise2=0.05 --shots=8 --seed=7'
```

`noise1` is a one-qubit depolarizing channel after every H. `noise2` is a
joint two-qubit depolarizing channel after each controlled phase and final
SWAP. At a site on `k` qubits, each shot chooses identity with probability
`1-p`; otherwise it uniformly chooses one of all `4^k` Pauli products,
including identity. The ensemble channel is
`D_p(ρ) = (1-p)ρ + p I/2^k` on the addressed qubits. A sampled identity needs
no noise kernel launch. The same seed, shot ID, and site ID produce the same
errors on CPU and GPU.

Fused execution retains these gate-level sites. If a stage has an error at
an internal site, that stage uses the original gate sequence; an error at
its final boundary runs after the fused stage. Batched noise trajectories
and readout errors have not yet been added.

## Measurements and layout

- [Unfused single-state baseline](reports/qft_unfused_baseline.md)
- [Fused single-state comparison](reports/qft_fusion.md)
- [Batch comparison](reports/qft_batch.md)

Run `python3 scripts/benchmark_qft_batch.py` to repeat the batch sweep.
Use `python3 scripts/benchmark_qft_fusion.py` for the single-state fusion
comparison. Both scripts save individual JSON records in `reports/`.

Source layout:

- `algorithms/qft/single/`: single-state CPU reference and GPU launcher/kernels.
- `algorithms/qft/batch/`: batch CPU reference and three GPU execution paths.
- `simulator/`: shared state type, noise, benchmark reporting, Vortex runner,
  and build rules.
- `scripts/`: Vortex setup and benchmark runners.
- `reports/`: measurements, raw records, and interpretation.
