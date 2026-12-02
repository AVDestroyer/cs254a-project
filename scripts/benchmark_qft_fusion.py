#!/usr/bin/env python3
"""Compare unfused and H-plus-controlled-phase fused QFT at fixed geometry."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import time


ROOT = Path(__file__).resolve().parents[1]
APP_DIR = ROOT / "third_party/vortex/build/tests/regression/qft_single"
RUNTIME_DIR = ROOT / "third_party/vortex/build/sw/runtime"
DEFAULT_OUTPUT = ROOT / "reports/qft_fusion_measurements.jsonl"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repeats", type=int, default=3)
    parser.add_argument("--sizes", type=int, nargs="+", default=[4, 8, 10, 12])
    parser.add_argument("--noise1", type=float)
    parser.add_argument("--noise2", type=float, default=0.0)
    parser.add_argument("--shots", type=int, default=1)
    parser.add_argument("--seed", type=int, default=7)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--no-build", action="store_true")
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error("--repeats must be positive")
    if any(size < 1 or size > 20 for size in args.sizes):
        parser.error("sizes must be between 1 and 20")
    if args.shots < 1:
        parser.error("shots must be positive")
    if args.noise1 is not None and not (0.0 <= args.noise1 <= 1.0 and
                                       0.0 <= args.noise2 <= 1.0):
        parser.error("noise probabilities must be in [0, 1]")
    if args.noise1 is None and args.noise2 != 0.0:
        parser.error("specify --noise1 when using --noise2")
    if not args.no_build:
        subprocess.run(["make", "-s", "qft-single-build"], cwd=ROOT, check=True)

    env = os.environ.copy()
    env["VORTEX_DRIVER"] = "simx"
    env["LD_LIBRARY_PATH"] = str(RUNTIME_DIR) + ":" + env.get("LD_LIBRARY_PATH", "")
    output = args.output or (ROOT / "reports/qft_fusion_noise_measurements.jsonl"
                             if args.noise1 is not None else DEFAULT_OUTPUT)
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w") as destination:
        for qubits in args.sizes:
            block, work = (8, 1) if qubits <= 4 else (16, 4)
            for fused in (False, True):
                for repeat in range(1, args.repeats + 1):
                    command = [str(APP_DIR / "qft_single"), f"-n{qubits}", f"-b{block}",
                               f"-w{work}", "-sindividual"]
                    if fused:
                        command.append("--fused")
                    if args.noise1 is not None:
                        command.extend((f"--noise1={args.noise1}",
                                        f"--noise2={args.noise2}",
                                        f"--shots={args.shots}", f"--seed={args.seed}"))
                    start = time.perf_counter()
                    process = subprocess.run(command, cwd=APP_DIR, env=env,
                                             text=True, stdout=subprocess.PIPE,
                                             stderr=subprocess.STDOUT, timeout=300)
                    prefix = "NOISE_JSON: " if args.noise1 is not None else "RESULT_JSON: "
                    result_line = next((line.removeprefix(prefix)
                                        for line in process.stdout.splitlines()
                                        if line.startswith(prefix)), None)
                    if result_line is None:
                        raise RuntimeError(f"QFT n={qubits}, fused={fused} has no {prefix}:\n"
                                           + process.stdout[-3000:])
                    result = json.loads(result_line)
                    if process.returncode or not result["passed"]:
                        raise RuntimeError(f"QFT n={qubits}, fused={fused} failed:\n"
                                           + process.stdout[-3000:])
                    record = {"variant": "fused" if fused else "unfused",
                              "repeat": repeat,
                              "process_wall_ms": (time.perf_counter() - start) * 1000.0,
                              **result}
                    destination.write(json.dumps(record, sort_keys=True) + "\n")
                    destination.flush()
                    print(f"n={qubits}, {'fused' if fused else 'unfused'}, "
                          f"run {repeat}: {result['device_cycles']} cycles, "
                          f"{result.get('launches', result.get('total_launches'))} launches, "
                          f"CPU {result.get('cpu_median_ms', result.get('cpu_ms')):.6f} ms",
                          flush=True)
    print(f"Saved raw results to {output}")


if __name__ == "__main__":
    main()
