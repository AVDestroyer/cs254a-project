#!/usr/bin/env python3
"""Measure the noiseless, unfused QFT before the Step 4 fusion experiment."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import time


ROOT = Path(__file__).resolve().parents[1]
APP_DIR = ROOT / "third_party/vortex/build/tests/regression/qft_single"
RUNTIME_DIR = ROOT / "third_party/vortex/build/sw/runtime"
DEFAULT_OUTPUT = ROOT / "reports/qft_unfused_baseline.jsonl"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repeats", type=int, default=3)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    parser.add_argument("--no-build", action="store_true")
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error("--repeats must be positive")

    if not args.no_build:
        subprocess.run(["make", "-s", "qft-single-build"], cwd=ROOT, check=True)

    env = os.environ.copy()
    env["VORTEX_DRIVER"] = "simx"
    env["LD_LIBRARY_PATH"] = str(RUNTIME_DIR) + ":" + env.get("LD_LIBRARY_PATH", "")
    cases = ((4, 8, 1), (8, 16, 4), (10, 16, 4), (12, 16, 4))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w") as destination:
        for qubits, block, work in cases:
            for repeat in range(1, args.repeats + 1):
                command = [str(APP_DIR / "qft_single"), f"-n{qubits}", f"-b{block}",
                           f"-w{work}", "-sindividual"]
                start = time.perf_counter()
                process = subprocess.run(command, cwd=APP_DIR, env=env,
                                         text=True, stdout=subprocess.PIPE,
                                         stderr=subprocess.STDOUT, timeout=300)
                result_line = next((line.removeprefix("RESULT_JSON: ")
                                    for line in process.stdout.splitlines()
                                    if line.startswith("RESULT_JSON: ")), None)
                if result_line is None:
                    raise RuntimeError(f"QFT n={qubits} produced no RESULT_JSON:\n"
                                       + process.stdout[-3000:])
                result = json.loads(result_line)
                if process.returncode or not result["passed"]:
                    raise RuntimeError(f"QFT n={qubits} failed:\n" + process.stdout[-3000:])
                record = {"repeat": repeat, "process_wall_ms":
                          (time.perf_counter() - start) * 1000.0, **result}
                destination.write(json.dumps(record, sort_keys=True) + "\n")
                destination.flush()
                print(f"n={qubits}, run {repeat}: CPU {result['cpu_median_ms']:.6f} ms, "
                      f"device {result['modeled_device_ms']:.6f} ms, "
                      f"{result['launches']} launches", flush=True)
    print(f"Saved raw results to {args.output}")


if __name__ == "__main__":
    main()
