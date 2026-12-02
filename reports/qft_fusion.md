# QFT stage fusion: correctness and performance

The QFT fused path is selected with `QFT_FUSED=1` (or `--fused` on the Vortex
host executable). The default remains the unfused path. Both run the same
noiseless circuit on the same deterministic dense input and use the same
optimized C++ CPU reference.

For each target qubit, the new kernel combines its H and all immediately
following controlled phases. For an amplitude pair `(a0, a1)` differing only
at target `t`, let `low` be the basis index's bits below `t`. The stage writes

```text
b0 = (a0 + a1) / sqrt(2)
b1 = exp(i*pi*low/2^t) * (a0 - a1) / sqrt(2)
```

The phase is the product of the original controlled phases. A table of
`exp(i*pi*j/2^(n-1))` is computed on the host once per run and uploaded before
the first launch. Every stage indexes that same table. The final bit-reversal
SWAPs still use the original kernel. At 12 qubits, this changes 12 H + 66
controlled-phase + 6 SWAP launches into 11 fused stage + 1 H + 6 SWAP
launches.

## Noiseless comparison

Run `python3 scripts/benchmark_qft_fusion.py` to reproduce the 4–12 qubit
comparison. It uses three runs of each variant and writes the individual
[`RESULT_JSON` records](qft_fusion_measurements.jsonl). The table gives the
median modeled device time for each variant. The CPU column is the median of
all six corresponding process-level CPU medians; each process already takes
the median of five warmed C++ executions. The 14-qubit row is one run of each
variant, using the same geometry; its [raw records](qft_fusion_n14.jsonl)
come from direct `make qft-simx` runs. Rerun it with
`python3 scripts/benchmark_qft_fusion.py --sizes 14 --repeats 1 --output reports/qft_fusion_n14.jsonl`.

All runs use Vortex SimX with a 400 MHz modeled clock, 16 cores, individual
submission, and **no noise**. Four qubits use block 8 and work per thread 1;
larger sizes use block 16 and work per thread 4. This holds geometry fixed
between variants and uses the previously validated 10/12-qubit setting.

| Qubits | CPU reference (ms) | Unfused GPU (ms) | Fused GPU (ms) | Device speedup from fusion | Launches, before → after |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 4 | 0.000336 | 0.027313 | 0.014573 | 1.87× | 12 → 6 |
| 8 | 0.009323 | 0.171795 | 0.067908 | 2.53× | 40 → 12 |
| 10 | 0.056829 | 0.259698 | 0.085930 | 3.02× | 60 → 15 |
| 12 | 0.291222 | 1.231873 | 0.237353 | 5.19× | 84 → 18 |
| 14 | 1.433–1.492 | 5.808610 | 1.008610 | 5.76× | 112 → 21 |

All 26 measured noiseless runs passed the CPU state comparison (24 runs at
4–12 qubits, two at 14 qubits). The largest maximum amplitude error in the
repeated comparison was `3.7e-8`; the 14-qubit fused run had `1.1e-8` error.
The 4-qubit direct DFT check also passed. At 14 qubits, the fused **modeled
device time** is below both CPU timings, by about 1.4–1.5×. The 12-qubit
crossover is less certain: this comparison's CPU median is 0.291 ms, while
the earlier [unfused baseline](qft_unfused_baseline.md) recorded 0.226 ms.
Those CPU timings vary with host conditions; the modeled GPU cycles were
stable across the repeated runs.

The lookup table is 16 KiB at 12 qubits and 64 KiB at 14 qubits. Its host
generation and SimX upload took a median 5.47 ms at 12 qubits and 21.02 ms
in the 14-qubit run. **Those setup costs are excluded from modeled device
cycles**, just as the initial-state upload is excluded. They are reported
separately; a single-shot end-to-end speedup is not established. The SimX
process wall time is also not a physical GPU runtime.

## Noisy trajectories

The fused path keeps the original per-gate noise-site IDs. If any sampled
nonidentity error is inside a stage, that stage executes the original gates
and errors in order. An error after the final controlled phase can run after
the fused stage. This preserves each sampled trajectory.

The following 10-qubit experiments use eight shots, seed 7, block 16, work
per thread 4, and the same sampled errors for both variants. Each row is one
run of each variant. Raw records are in the [low-noise](qft_fusion_noise_low.jsonl)
and [high-noise](qft_fusion_noise_high.jsonl) files.

```bash
python3 scripts/benchmark_qft_fusion.py --sizes 10 --repeats 1 --noise1 0.02 --noise2 0.05 --shots 8 --seed 7 --output reports/qft_fusion_noise_low.jsonl
python3 scripts/benchmark_qft_fusion.py --sizes 10 --repeats 1 --noise1 0.20 --noise2 0.20 --shots 8 --seed 7 --output reports/qft_fusion_noise_high.jsonl
```

| `noise1` / `noise2` | Unfused modeled time (ms) | Fused modeled time (ms) | Device speedup | Launches, before → after | Fused / fallback stages |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0.02 / 0.05 | 2.219388 | 1.144373 | 1.94× | 500 → 225 | 59 / 13 |
| 0.20 / 0.20 | 2.718818 | 2.266233 | 1.20× | 573 → 460 | 30 / 42 |

All four noisy runs passed the CPU trajectory state checks. Both variants
produced identical measurement counts at each noise rate. The larger noise
rate forces more stage fallbacks and reduces the benefit of fusion. Phase
table setup was 12.44 ms and 13.37 ms across the eight fused shots at the
low and high rates respectively, outside modeled device cycles.

## Interpretation

The fused QFT reduces full-state traversals and launch count substantially.
The speedup grows with state size under the tested geometry. It remains a
QFT-specific stage kernel; the general bounded-fusion selector, fusion for
other circuits, and table reuse across shots are still open work.
