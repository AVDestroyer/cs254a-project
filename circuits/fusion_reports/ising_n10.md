# ising_n10 fused block report

Fusion width: `k_max=3`. This is the runtime `fuse_gates` result for [`../ising_n10.qasm`](../ising_n10.qasm). Kernel assignment assumes the project's 16-lane, tensor-enabled Vortex build.

| Qubits | Primitive gates | Fused blocks | Diagonal | Scalar dense | MMA |
|---:|---:|---:|---:|---:|---:|
| 10 | 415 | 55 | 21 | 34 | 0 |

MMA block IDs: none.

| Block | Qubits | Width | U1 | U2 | CX | Compiled result | GPU kernel |
|---:|---|---:|---:|---:|---:|---|---|
| 0 | 0 | 1 | 2 | 1 | 0 | dense | scalar |
| 1 | 1 | 1 | 2 | 1 | 0 | dense | scalar |
| 2 | 0, 1 | 2 | 5 | 2 | 2 | dense | scalar |
| 3 | 2 | 1 | 2 | 1 | 0 | dense | scalar |
| 4 | 3 | 1 | 2 | 1 | 0 | dense | scalar |
| 5 | 2, 3 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 6 | 1, 2 | 2 | 7 | 4 | 2 | dense | scalar |
| 7 | 0, 1 | 2 | 5 | 2 | 2 | dense | scalar |
| 8 | 4 | 1 | 2 | 1 | 0 | dense | scalar |
| 9 | 5 | 1 | 2 | 1 | 0 | dense | scalar |
| 10 | 4, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 11 | 3, 4 | 2 | 7 | 4 | 2 | dense | scalar |
| 12 | 2, 3 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 13 | 1, 2 | 2 | 7 | 4 | 2 | dense | scalar |
| 14 | 0, 1 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 15 | 6 | 1 | 2 | 1 | 0 | dense | scalar |
| 16 | 7 | 1 | 2 | 1 | 0 | dense | scalar |
| 17 | 6, 7 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 18 | 5, 6 | 2 | 7 | 4 | 2 | dense | scalar |
| 19 | 4, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 20 | 3, 4 | 2 | 7 | 4 | 2 | dense | scalar |
| 21 | 2, 3 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 22 | 1, 2 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 23 | 0, 1 | 2 | 5 | 2 | 2 | dense | scalar |
| 24 | 8 | 1 | 2 | 1 | 0 | dense | scalar |
| 25 | 9 | 1 | 2 | 1 | 0 | dense | scalar |
| 26 | 8, 9 | 2 | 5 | 2 | 2 | dense | scalar |
| 27 | 7, 8 | 2 | 7 | 4 | 2 | dense | scalar |
| 28 | 6, 7 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 29 | 5, 6 | 2 | 7 | 4 | 2 | dense | scalar |
| 30 | 4, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 31 | 3, 4 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 32 | 2, 3 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 33 | 1, 2 | 2 | 7 | 4 | 2 | dense | scalar |
| 34 | 0, 1 | 2 | 5 | 2 | 2 | dense | scalar |
| 35 | 8, 9 | 2 | 5 | 2 | 2 | dense | scalar |
| 36 | 7, 8 | 2 | 7 | 4 | 2 | dense | scalar |
| 37 | 6, 7 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 38 | 5, 6 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 39 | 4, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 40 | 3, 4 | 2 | 7 | 4 | 2 | dense | scalar |
| 41 | 2, 3 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 42 | 1, 2 | 2 | 7 | 4 | 2 | dense | scalar |
| 43 | 8, 9 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 44 | 7, 8 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 45 | 6, 7 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 46 | 5, 6 | 2 | 7 | 4 | 2 | dense | scalar |
| 47 | 4, 5 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 48 | 3, 4 | 2 | 7 | 4 | 2 | dense | scalar |
| 49 | 8, 9 | 2 | 5 | 2 | 2 | dense | scalar |
| 50 | 7, 8 | 2 | 7 | 4 | 2 | dense | scalar |
| 51 | 6, 7 | 2 | 3 | 0 | 2 | diagonal | scalar |
| 52 | 5, 6 | 2 | 7 | 4 | 2 | dense | scalar |
| 53 | 8, 9 | 2 | 5 | 2 | 2 | dense | scalar |
| 54 | 7, 8 | 2 | 7 | 4 | 2 | dense | scalar |
