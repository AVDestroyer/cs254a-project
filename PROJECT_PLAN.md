# QFT simulator project plan

## Goal and measurement policy

Use QFT as the single algorithmic workload for studying manually written
Vortex GPU statevector kernels. Compare the same deterministic circuit and
inputs against an optimized C++ CPU reference. The headline GPU metric is
**modeled device time**, calculated from Vortex cycles and its configured
clock. Report host setup, data movement, and SimX wall time separately;
SimX wall time is not physical GPU execution time.

For a batch of `B` independent states, compare total CPU time for `B` states
with total modeled GPU time for those same `B` states. Report effective time
per state as a derived throughput measure, not as single-run latency.

## Single-state baseline — implemented

The single-state path has one launch per H, controlled phase, or final SWAP
in its unfused mode. The fused mode combines each H(target) with its
immediately following controlled phases in one amplitude-pair kernel. A
single phase table serves all targets; final swaps remain separate. Both
modes check against the C++ CPU reference and, for small states, a direct DFT.
The [baseline](reports/qft_unfused_baseline.md) and
[fusion report](reports/qft_fusion.md) record modeled cycles, launches,
correctness, CPU time, and table setup.

## Noise trajectories — implemented for single states

One-qubit depolarizing sites follow H; joint two-qubit sites follow each
controlled phase and final SWAP. Site IDs follow circuit order, independent
of GPU geometry. Each shot samples Pauli errors reproducibly from seed,
shot ID, and site ID. The CPU and GPU apply the same errors. Fused stages
run directly when no internal site has a sampled nonidentity error; otherwise
they execute the original gates and noise operations in order. Measurement
outcomes are sampled from final statevectors. Readout errors remain future
work.

## Batched execution — three initial paths implemented

Run a fixed set of distinct input states through the same noiseless QFT.
Compare three GPU methods against the same matched C++ CPU batch:

1. **Serial fused:** repeat the fused single-state GPU run `B` times.
2. **Manual batched:** give the fused stage and SWAP kernels a batch
   dimension, with batch index contiguous in memory.
3. **ELL batched:** build a two-slot ELL operator for each fused stage or
   SWAP and compute a sparse matrix–dense batch product. Alternate input
   and output buffers between operators.

The ELL operators are built directly to validate the execution kernel.
Measure modeled cycles, launches, CPU batch time, host layout conversion,
operator construction/upload, and state error. Sweep batch size and qubit
count to find when sharing launches and operator data pays off. Cap ELL
materialization by memory use. The [batch report](reports/qft_batch.md)
records the initial comparison.

**Next BQSim experiment:** implement an actual decision diagram for the
fused QFT operators, convert its rows to ELL, and compare direct ELL
construction with DD construction plus conversion as the number of reused
batches grows. Keep compilation and transfer costs visible.

**Next noise experiment:** batch trajectories that share an error-free
fused stage, while preserving their distinct statevectors and original
per-shot noise sites. Measure grouping, movement, and fallback costs. A
shared operator alone is insufficient when sampled internal errors differ.

## TQSim-style shot reuse — planned

Partition the noisy QFT into segments at explicit noise boundaries. First
measure independent trajectories and exact reuse of identical sampled
prefixes. Then implement a branching tree that shares noisy prefixes across
descendant shots. Evaluate its correlation and accuracy loss across seeds
against independent trajectories, with and without batched segment execution.
Count state copies, device memory, modeled time, and host planning.

## Complex MMA experiment — planned

QFT stage and SWAP operators are sparse, so the ELL and manual paths are the
primary implementations. Add a separate dense local fused operator when
testing complex matrix-multiply-accumulate units. Begin with four FP32 real
MMAs for a complex product, then measure packing, execution, and unpacking
against scalar dense and ELL paths. Report precision and utilization rather
than assuming MMA benefits sparse QFT stages.
