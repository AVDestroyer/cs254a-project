# adder_n10 fused block report

Fusion width: `k_max=3`. This is the runtime `fuse_gates` result for [`../adder_n10.qasm`](../adder_n10.qasm). Kernel assignment assumes the project's 16-lane, tensor-enabled Vortex build.

| Qubits | Primitive gates | Fused blocks | Diagonal | Scalar dense | MMA |
|---:|---:|---:|---:|---:|---:|
| 10 | 176 | 52 | 7 | 43 | 2 |

MMA block IDs: 2, 22.

| Block | Qubits | Width | U1 | U2 | CX | Compiled result | GPU kernel |
|---:|---|---:|---:|---:|---:|---|---|
| 0 | 1 | 1 | 1 | 2 | 0 | dense | scalar |
| 1 | 5 | 1 | 1 | 2 | 0 | dense | scalar |
| 2 | 0, 1, 5 | 3 | 10 | 2 | 8 | dense | MMA |
| 3 | 2, 6 | 2 | 1 | 2 | 1 | dense | scalar |
| 4 | 1, 2 | 2 | 2 | 1 | 1 | dense | scalar |
| 5 | 2, 6 | 2 | 1 | 0 | 1 | dense | scalar |
| 6 | 1, 2 | 2 | 1 | 0 | 1 | dense | scalar |
| 7 | 2, 6 | 2 | 2 | 0 | 1 | dense | scalar |
| 8 | 1, 2 | 2 | 2 | 1 | 1 | dense | scalar |
| 9 | 1, 6 | 2 | 2 | 0 | 2 | diagonal | scalar |
| 10 | 3, 7 | 2 | 1 | 2 | 1 | dense | scalar |
| 11 | 2, 3 | 2 | 2 | 1 | 1 | dense | scalar |
| 12 | 3, 7 | 2 | 1 | 0 | 1 | dense | scalar |
| 13 | 2, 3 | 2 | 1 | 0 | 1 | dense | scalar |
| 14 | 3, 7 | 2 | 2 | 0 | 1 | dense | scalar |
| 15 | 2, 3 | 2 | 2 | 1 | 1 | dense | scalar |
| 16 | 2, 7 | 2 | 2 | 0 | 2 | diagonal | scalar |
| 17 | 4, 8 | 2 | 1 | 2 | 1 | dense | scalar |
| 18 | 3, 4 | 2 | 2 | 1 | 1 | dense | scalar |
| 19 | 4, 8 | 2 | 1 | 0 | 1 | dense | scalar |
| 20 | 3, 4 | 2 | 1 | 0 | 1 | dense | scalar |
| 21 | 4, 8 | 2 | 2 | 0 | 1 | dense | scalar |
| 22 | 3, 4, 9 | 3 | 4 | 2 | 2 | dense | MMA |
| 23 | 3, 8 | 2 | 2 | 0 | 2 | diagonal | scalar |
| 24 | 4, 8 | 2 | 1 | 0 | 1 | dense | scalar |
| 25 | 3, 4 | 2 | 1 | 0 | 1 | dense | scalar |
| 26 | 4, 8 | 2 | 2 | 0 | 1 | dense | scalar |
| 27 | 3, 4 | 2 | 2 | 1 | 1 | dense | scalar |
| 28 | 3, 8 | 2 | 2 | 0 | 2 | diagonal | scalar |
| 29 | 3, 4 | 2 | 0 | 0 | 1 | dense | scalar |
| 30 | 3, 8 | 2 | 2 | 1 | 1 | dense | scalar |
| 31 | 3, 7 | 2 | 1 | 0 | 1 | dense | scalar |
| 32 | 2, 3 | 2 | 1 | 0 | 1 | dense | scalar |
| 33 | 3, 7 | 2 | 2 | 0 | 1 | dense | scalar |
| 34 | 2, 3 | 2 | 2 | 1 | 1 | dense | scalar |
| 35 | 2, 7 | 2 | 2 | 0 | 2 | diagonal | scalar |
| 36 | 2, 3 | 2 | 0 | 0 | 1 | dense | scalar |
| 37 | 2, 7 | 2 | 2 | 1 | 1 | dense | scalar |
| 38 | 2, 6 | 2 | 1 | 0 | 1 | dense | scalar |
| 39 | 1, 2 | 2 | 1 | 0 | 1 | dense | scalar |
| 40 | 2, 6 | 2 | 2 | 0 | 1 | dense | scalar |
| 41 | 1, 2 | 2 | 2 | 1 | 1 | dense | scalar |
| 42 | 1, 6 | 2 | 2 | 0 | 2 | diagonal | scalar |
| 43 | 1, 2 | 2 | 0 | 0 | 1 | dense | scalar |
| 44 | 1, 6 | 2 | 2 | 1 | 1 | dense | scalar |
| 45 | 1, 5 | 2 | 1 | 0 | 1 | dense | scalar |
| 46 | 0, 1 | 2 | 1 | 0 | 1 | dense | scalar |
| 47 | 1, 5 | 2 | 2 | 0 | 1 | dense | scalar |
| 48 | 0, 1 | 2 | 2 | 1 | 1 | dense | scalar |
| 49 | 0, 5 | 2 | 2 | 0 | 2 | diagonal | scalar |
| 50 | 0, 1 | 2 | 0 | 0 | 1 | dense | scalar |
| 51 | 0, 5 | 2 | 0 | 0 | 1 | dense | scalar |
