# qaoa_n6 fused block report

Fusion width: `k_max=3`. This is the runtime `fuse_gates` result for [`../qaoa_n6.qasm`](../qaoa_n6.qasm). Kernel assignment assumes the project's 16-lane, tensor-enabled Vortex build.

| Qubits | Primitive gates | Fused blocks | Diagonal | Scalar dense | MMA |
|---:|---:|---:|---:|---:|---:|
| 6 | 386 | 24 | 0 | 24 | 0 |

MMA block IDs: none.

| Block | Qubits | Width | U1 | U2 | CX | Compiled result | GPU kernel |
|---:|---|---:|---:|---:|---:|---|---|
| 0 | 0 | 1 | 3 | 2 | 0 | dense | scalar |
| 1 | 1 | 1 | 3 | 2 | 0 | dense | scalar |
| 2 | 0, 1 | 2 | 10 | 6 | 3 | dense | scalar |
| 3 | 2 | 1 | 3 | 2 | 0 | dense | scalar |
| 4 | 0, 2 | 2 | 10 | 7 | 3 | dense | scalar |
| 5 | 1, 2 | 2 | 10 | 6 | 3 | dense | scalar |
| 6 | 3 | 1 | 3 | 2 | 0 | dense | scalar |
| 7 | 1, 3 | 2 | 11 | 8 | 3 | dense | scalar |
| 8 | 4 | 1 | 3 | 2 | 0 | dense | scalar |
| 9 | 2, 4 | 2 | 11 | 7 | 3 | dense | scalar |
| 10 | 3, 4 | 2 | 10 | 6 | 3 | dense | scalar |
| 11 | 5 | 1 | 3 | 2 | 0 | dense | scalar |
| 12 | 0, 5 | 2 | 11 | 8 | 3 | dense | scalar |
| 13 | 0, 1 | 2 | 8 | 6 | 3 | dense | scalar |
| 14 | 0, 2 | 2 | 7 | 5 | 3 | dense | scalar |
| 15 | 1, 2 | 2 | 8 | 6 | 3 | dense | scalar |
| 16 | 4, 5 | 2 | 11 | 8 | 3 | dense | scalar |
| 17 | 2, 4 | 2 | 11 | 7 | 3 | dense | scalar |
| 18 | 3, 5 | 2 | 13 | 8 | 3 | dense | scalar |
| 19 | 1, 3 | 2 | 10 | 6 | 3 | dense | scalar |
| 20 | 3, 4 | 2 | 8 | 6 | 3 | dense | scalar |
| 21 | 0, 5 | 2 | 10 | 6 | 3 | dense | scalar |
| 22 | 4, 5 | 2 | 10 | 6 | 3 | dense | scalar |
| 23 | 3, 5 | 2 | 13 | 8 | 3 | dense | scalar |
