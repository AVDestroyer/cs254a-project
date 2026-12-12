# Circuits

`qft_n10.qasm` contains the QFT circuit. The other four circuits are adapted
from the `*_transpiled.qasm` files in
[QASMBench](https://github.com/pnnl/QASMBench) at commit
`357b942396d5c2b7cbc1c229c585a6ef5ccaebac`. Their license is preserved in
[QASMBench-LICENSE](QASMBench-LICENSE).

The simulator accepts `u1`, `u2`, and `cx` on a single register named `q`.
The files here use `rz(θ) → u1(θ)`, `sx → u2(-pi/2,pi/2)`, and
`x → u2(0,pi); u1(pi); u2(0,pi)`. The first two replacements differ only by
global phase. Multiple quantum registers were flattened in declaration order.
Barriers and terminal measurements were removed so the simulator can return
the premeasurement statevector. QPE and adder originally measure only some
qubits; this simulator samples all qubits, so compare statevectors rather than
their original measurement distributions. Noise is applied at the normalized
primitive gate sites.

The GPU program constructs fused versions in memory. For the four QASMBench
circuits, `k_max=3` and the tensor-enabled 16-lane Vortex build give:

| Circuit | Qubits | Primitive gates | Fused blocks | Diagonal blocks | MMA blocks | Block report |
|---|---:|---:|---:|---:|---:|---|
| QAOA | 6 | 386 | 24 | 0 | 0 | [qaoa_n6](fusion_reports/qaoa_n6.md) |
| QPE | 9 | 159 | 35 | 12 | 0 | [qpe_n9](fusion_reports/qpe_n9.md) |
| Adder | 10 | 176 | 52 | 7 | 2 | [adder_n10](fusion_reports/adder_n10.md) |
| Ising | 10 | 415 | 55 | 21 | 0 | [ising_n10](fusion_reports/ising_n10.md) |

The adder's blocks **2 and 22** are dense three-qubit blocks and meet the
current MMA dispatch condition. The other circuits use scalar fused gates.
Each report lists every block's qubits, component gates, compiled matrix type,
and GPU dispatch. Reports are snapshots of runtime fusion; they are not input
files for the simulator.

One-shot CPU and modeled GPU timings are in [performance.md](performance.md).

From the repository root, for example:

```bash
./build/gpu_sim --qasm=circuits/adder_n10.qasm --shots=1 --seed=7
./build/cpu_sim --ideal-only --qasm=circuits/adder_n10.qasm --shots=1 --seed=7
```
