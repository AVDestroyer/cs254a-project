## 1. Build

Run these commands from the repository root:

```bash
make cpu
./scripts/setup-vortex.sh  # First GPU build only
make gpu
```

The binaries are `build/cpu_sim`, `build/gpu_sim`, and `build/kernel.vxbin`.
After the Vortex setup, rebuild with `make cpu gpu`. Run the GPU binary from
the repository root so it can find `build/kernel.vxbin`.

## 2. Run

Both programs read a QASM file with `--qasm=PATH` and accept `--shots=N` and
`--seed=N`. Without `--qasm`, they use `circuits/qft_n10.qasm`.

```bash
./build/cpu_sim --qasm=circuits/adder_n10.qasm --shots=1 --seed=7
VORTEX_DRIVER=simx ./build/gpu_sim --qasm=circuits/adder_n10.qasm --shots=1 --seed=7
```

The CPU program runs ideal, fused, noisy, and TQSim cases; `--ideal-only` runs
only its unfused ideal case. The GPU program runs ideal and fused cases;
`--noise` also runs noisy and TQSim cases. The GPU accepts
`--fusion-width=N` (default `3`). The CPU defaults to 32,000 shots and the GPU
to one, so specify `--shots` when comparing them.

## 3. Results

For each circuit, we will record CPU elapsed time for `2^15` (32,768) shots
and GPU device cycles for 16 shots. The runs include ideal, fused, noisy, and
TQSim modes; noisy results will also include average fidelity. Use the same
seed and fusion width for each circuit:

```bash
for circuit in circuits/*.qasm; do
  ./build/cpu_sim --qasm="$circuit" --shots=32768 --seed=7
  VORTEX_DRIVER=simx ./build/gpu_sim --qasm="$circuit" --shots=16 --seed=7 --noise --fusion-width=3
done
```

With 16 cores and one shot per core, 32,768 ideal shots require approximately
`32768 / 16 = 2048` waves. From a 16-shot cycle count `C16`, estimate modeled
device time as `2048 × C16 / 400,000,000` seconds. This is a throughput
estimate: multiplying `C16` also repeats the launch overhead measured in that
run. Noisy runs can fall back to the CPU, and TQSim changes its subcircuit plan
with shot count, so their 16-shot cycles cannot be scaled by the same factor.
