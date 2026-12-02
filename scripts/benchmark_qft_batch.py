#!/usr/bin/env python3
"""Compare three fused QFT batch execution methods on identical inputs."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import time


ROOT = Path(__file__).resolve().parents[1]
APP_DIR = ROOT / "third_party/vortex/build/tests/regression/qft_batch"
RUNTIME_DIR = ROOT / "third_party/vortex/build/sw/runtime"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qubits", type=int, nargs="+", default=[8, 10])
    parser.add_argument("--batch-sizes", type=int, nargs="+", default=[1, 4, 8])
    parser.add_argument("--repeats", type=int, default=2)
    parser.add_argument("--block", type=int, default=16)
    parser.add_argument("--work", type=int, default=4)
    parser.add_argument("--no-build", action="store_true")
    parser.add_argument("--output", type=Path,
                        default=ROOT / "reports/qft_batch_measurements.jsonl")
    args = parser.parse_args()
    if args.repeats < 1 or any(n < 1 or n > 20 for n in args.qubits) or \
            any(batch < 1 or batch > 64 for batch in args.batch_sizes):
        parser.error("invalid repeat count, qubit count, or batch size")
    if not args.no_build:
        subprocess.run(["make", "-s", "qft-batch-build"], cwd=ROOT, check=True)

    env = os.environ.copy()
    env["VORTEX_DRIVER"] = "simx"
    env["LD_LIBRARY_PATH"] = str(RUNTIME_DIR) + ":" + env.get("LD_LIBRARY_PATH", "")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w") as destination:
        for qubits in args.qubits:
            for batch_size in args.batch_sizes:
                for method in ("serial", "manual", "ell"):
                    for repeat in range(1, args.repeats + 1):
                        command = [str(APP_DIR / "qft_batch"), f"-n{qubits}",
                                   f"-B{batch_size}", f"-m{method}",
                                   f"-b{args.block}", f"-w{args.work}",
                                   "-sindividual"]
                        start = time.perf_counter()
                        process = subprocess.run(command, cwd=APP_DIR, env=env,
                                                 text=True, stdout=subprocess.PIPE,
                                                 stderr=subprocess.STDOUT, timeout=300)
                        result_line = next((line.removeprefix("BATCH_JSON: ")
                                            for line in process.stdout.splitlines()
                                            if line.startswith("BATCH_JSON: ")), None)
                        if result_line is None:
                            raise RuntimeError(f"QFT batch failed: {command}\n"
                                               + process.stdout[-3000:])
                        result = json.loads(result_line)
                        if process.returncode or not result["passed"]:
                            raise RuntimeError(f"QFT batch incorrect: {command}\n"
                                               + process.stdout[-3000:])
                        record = {"repeat": repeat,
                                  "process_wall_ms": (time.perf_counter() - start) * 1000.0,
                                  **result}
                        destination.write(json.dumps(record, sort_keys=True) + "\n")
                        destination.flush()
                        print(f"n={qubits}, B={batch_size}, {method}, run {repeat}: "
                              f"{result['device_cycles']} cycles, "
                              f"{result['launches']} launches", flush=True)
    print(f"Saved raw results to {args.output}")


if __name__ == "__main__":
    main()
