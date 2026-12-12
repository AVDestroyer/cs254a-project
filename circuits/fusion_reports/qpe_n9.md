# qpe_n9 fused block report

Fusion width: `k_max=3`. This is the runtime `fuse_gates` result for [`../qpe_n9.qasm`](../qpe_n9.qasm). Kernel assignment assumes the project's 16-lane, tensor-enabled Vortex build.

| Qubits | Primitive gates | Fused blocks | Diagonal | Scalar dense | MMA |
|---:|---:|---:|---:|---:|---:|
| 9 | 159 | 35 | 12 | 23 | 0 |

MMA block IDs: none.

| Block | Qubits | Width | U1 | U2 | CX | Compiled result | GPU kernel |
|---:|---|---:|---:|---:|---:|---|---|
| 0 | 0 | 1 | 2 | 1 | 0 | dense | scalar |
| 1 | 1 | 1 | 2 | 1 | 0 | dense | scalar |
| 2 | 2 | 1 | 2 | 1 | 0 | dense | scalar |
| 3 | 3 | 1 | 2 | 1 | 0 | dense | scalar |
| 4 | 4 | 1 | 2 | 1 | 0 | dense | scalar |
| 5 | 5 | 1 | 2 | 1 | 0 | dense | scalar |
| 6 | 6 | 1 | 1 | 2 | 0 | dense | scalar |
| 7 | 7 | 1 | 3 | 3 | 0 | dense | scalar |
| 8 | 8 | 1 | 3 | 3 | 0 | dense | scalar |
| 9 | 6, 7 | 2 | 1 | 0 | 1 | dense | scalar |
| 10 | 5, 7 | 2 | 1 | 0 | 1 | dense | scalar |
| 11 | 6, 7 | 2 | 2 | 0 | 1 | dense | scalar |
| 12 | 5, 7 | 2 | 2 | 1 | 1 | dense | scalar |
| 13 | 5, 6 | 2 | 2 | 0 | 2 | diagonal | scalar |
| 14 | 7, 8 | 2 | 4 | 2 | 1 | dense | scalar |
| 15 | 6, 7 | 2 | 1 | 0 | 1 | dense | scalar |
| 16 | 5, 7 | 2 | 1 | 0 | 1 | dense | scalar |
| 17 | 6, 7 | 2 | 2 | 0 | 1 | dense | scalar |
| 18 | 5, 7 | 2 | 2 | 1 | 1 | dense | scalar |
| 19 | 5, 6 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 20 | 0, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 21 | 1, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 22 | 2, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 23 | 3, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 24 | 4, 5 | 2 | 4 | 1 | 2 | dense | scalar |
| 25 | 0, 4 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 26 | 1, 4 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 27 | 2, 4 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 28 | 3, 4 | 2 | 4 | 1 | 2 | dense | scalar |
| 29 | 0, 3 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 30 | 1, 3 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 31 | 2, 3 | 2 | 4 | 1 | 2 | dense | scalar |
| 32 | 0, 2 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 33 | 1, 2 | 2 | 4 | 1 | 2 | dense | scalar |
| 34 | 0, 1 | 2 | 6 | 2 | 2 | dense | scalar |
