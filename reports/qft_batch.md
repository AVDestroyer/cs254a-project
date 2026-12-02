# Three fused QFT batch methods

The batch contains distinct deterministic input statevectors that all undergo
the same noiseless QFT. The matched C++ CPU reference executes that same
number of QFTs. Each GPU method uses fused H-plus-controlled-phase stages;
the final swaps remain separate operations. All paths use FP32 complex
amplitudes and check every batch member against its CPU result.

The three methods are:

- **`serial`:** run the fused single-state kernels once per input, creating a
  runner and uploading the phase table for each input. This is the repeated
  GPU baseline.
- **`manual`:** one fused stage kernel handles all `(amplitude pair, batch)`
  tasks; batch index is contiguous in memory. A single phase table serves
  the batch.
- **`ell`:** each fused stage is a two-slot ELL operator, and each final swap
  is a one-nonzero-per-row ELL operator stored in the same two-slot format.
  The GPU computes `output = operator × batch` and alternates two state
  buffers between operations. Operators are constructed directly from the
  QFT formula and uploaded before execution.

Run the experiment with:

```bash
python3 scripts/benchmark_qft_batch.py --qubits 8 10 --batch-sizes 1 4 --repeats 2
python3 scripts/benchmark_qft_batch.py --qubits 10 --batch-sizes 8 --repeats 1 --output reports/qft_batch_b8.jsonl
```

The first command's [raw records](qft_batch_measurements.jsonl) contain two
runs per configuration. The [batch-eight records](qft_batch_b8.jsonl) contain
one run per method. All use individual submission, a 16-thread block,
approximately four tasks per thread, a 400 MHz modeled clock, and the same
16-core Vortex configuration. Times below are **total modeled device time
for the complete batch**, with medians for the repeated cases.

| Qubits | Batch | Serial fused (ms) | Manual batched (ms) | ELL batched (ms) | Launches: serial / manual / ELL |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 8 | 1 | 0.067958 | 0.077942 | 0.108590 | 12 / 12 / 12 |
| 8 | 4 | 0.271830 | 0.078327 | 0.109463 | 48 / 12 / 12 |
| 10 | 1 | 0.086010 | 0.098355 | 0.136055 | 15 / 15 / 15 |
| 10 | 4 | 0.344040 | 0.220895 | 0.517628 | 60 / 15 / 15 |
| 10 | 8 | 0.688080 | 0.412502 | 1.027875 | 120 / 15 / 15 |

All 27 measured runs passed the CPU comparison: 24 repeated runs plus three
batch-eight runs. Maximum amplitude errors were at most `4.5e-8`; maximum
state-norm errors were at most `5.2e-7`. Small mixed-API checks also passed
for manual batching with command submission and ELL batching with draw
submission.

At batch size one, repeating the specialized fused kernel is fastest. At
eight qubits and batch size four, manual batching is 3.47× faster than the
serial GPU baseline in modeled device time; ELL is 2.48× faster. At ten
qubits and batch sizes four and eight, manual batching is 1.56× and 1.67×
faster than serial, while the generic ELL kernel is slower than serial.
The ELL row kernel performs additional index and complex-multiply work;
fewer launches alone do not guarantee lower device time.

The CPU batch median varied noticeably between processes. At ten qubits,
batch size four, the recorded CPU medians ranged from 0.198 to 0.558 ms;
manual batching's modeled device time was 0.221 ms. At batch size eight,
the CPU medians ranged from 0.329 to 0.857 ms and manual batching took
0.413 ms. Both GPU values fall inside their CPU ranges, so these data do
not establish a stable CPU/GPU crossover. They are modeled-device comparisons,
not end-to-end host latency claims.

Operator setup is especially important for ELL. At ten qubits, each ELL
batch uploads 360 KiB of operator data; the median host construction and
SimX upload time at batch size four was about 241 ms. Manual batching uploads
one 4 KiB phase table, taking about 3.2 ms of host setup in that case.
These setup costs, state uploads, and layout conversion are outside modeled
kernel cycles and appear separately in `BATCH_JSON`. They need amortization
or a different representation before ELL is attractive for this workload.
The direct ELL construction here validates the kernel; the planned
decision-diagram-to-ELL compiler has not yet been implemented.
