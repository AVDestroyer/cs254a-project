# Unfused QFT baseline before gate fusion

This is the noiseless QFT implemented as one Vortex kernel launch per H,
controlled-phase, and final SWAP operation. It starts from the same
deterministic dense complex state on the CPU and GPU. This baseline will be
used to evaluate the Step 4 fusion kernel.

Run `python3 scripts/benchmark_qft_unfused.py` to repeat the experiment. The
script builds QFT, runs each size three times with individual submission, and
stores every `RESULT_JSON` record in
[`qft_unfused_baseline.jsonl`](qft_unfused_baseline.jsonl). Each reported CPU
time is the median of five warmed executions of the matched optimized C++
reference; the table takes the median of the three process results. Modeled
device time is Vortex cycles divided by its 400 MHz clock. It is **not** the
host time required to run SimX or a measurement on a physical GPU.

The Vortex configuration has 16 cores, 4 warps per core, and 4 threads per
warp. The 4-qubit case uses block size 8 and work per thread 1. The 8-, 10-,
and 12-qubit cases use block size 16 and work per thread 4, the setting found
best for 10 qubits in the Step 2 sweep and previously validated at 12 qubits.
This is a fixed starting geometry for the other sizes, not a claim that it is
optimal at each size.

| Qubits | H / controlled phase / SWAP launches | Total launches | CPU median (ms) | Modeled GPU (ms) | GPU / CPU |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 4 | 4 / 6 / 2 | 12 | 0.000261 | 0.027312 | 104.7× |
| 8 | 8 / 28 / 4 | 40 | 0.007795 | 0.171795 | 22.0× |
| 10 | 10 / 45 / 5 | 60 | 0.042572 | 0.259698 | 6.1× |
| 12 | 12 / 66 / 6 | 84 | 0.225531 | 1.231872 | 5.5× |

All 12 runs passed the CPU/GPU state check. The largest maximum amplitude
error was `3.7e-8`; the reported state norms ranged from `0.999999208` to
`0.999999813`.

## What the results say

At all four measured sizes, modeled GPU time is higher than the matched CPU
time. The gap narrows as the state grows, from about 22× at eight qubits to
5.5× at twelve. The four-qubit CPU run takes only about 0.26 microseconds, so
its ratio is especially sensitive to timer and host variation. These results
do not establish a crossover at a larger size.

The controlled-phase gates dominate the launch count: 66 of 84 launches at
12 qubits. Fusing each target's H and following controlled phases into one
stage kernel would reduce that circuit to 12 stage launches plus 6 SWAP
launches, or 18 total. This is a **launch-count target**, not a predicted
speedup: the fused stage must still evaluate phases and move amplitudes. The
fusion experiment should compare modeled cycles, state accuracy, and the
same CPU reference against this baseline.

The modeled GPU time rises only about 1.5× from eight to ten qubits, even
though the state grows 4×. At eight qubits, the selected geometry launches
only two CTAs for an H pass and four for a phase pass, leaving many of the 16
cores without work. At ten qubits those grids grow to eight and sixteen CTAs.
Better core occupancy is a plausible explanation for the modest time increase;
the current measurements do not isolate occupancy from other effects.
