#!/usr/bin/env python3
"""Group u1/u2/cx OpenQASM 2 gates into ordered fused gates.

Example: python3 scripts/fuse_gates.py algorithms/qft/shared/qft_n10.qasm -k 3
The output is OpenQASM 2 with one named gate call per block.
"""

import argparse
import re
from dataclasses import dataclass, field
from pathlib import Path

from parse_qasm import ARG_RE, GATE_RE

QREG_RE = re.compile(r"qreg q\[(\d+)\];")


@dataclass(frozen=True)
class Gate:
    name: str
    param_text: tuple[str, ...]
    qubits: tuple[int, ...]

    @property
    def diagonal(self) -> bool:
        return self.name == "u1"


@dataclass
class Block:
    idx: int
    gates: list[Gate] = field(default_factory=list)
    qubits: set[int] = field(default_factory=set)
    diagonal: bool = True

    def append(self, gate: Gate) -> None:
        self.gates.append(gate)
        self.qubits.update(gate.qubits)
        self.diagonal &= gate.diagonal


def read_qasm(path: Path) -> tuple[int, list[Gate]]:
    qubit_count = None
    gates = []
    for line in path.read_text().splitlines():
        line = line.split("//", 1)[0].strip()
        if not line or line.startswith(("OPENQASM", "include")):
            continue
        register = QREG_RE.fullmatch(line)
        if register:
            qubit_count = int(register.group(1))
            continue
        match = GATE_RE.fullmatch(line)
        if match is None or qubit_count is None:
            raise ValueError(f"unsupported QASM instruction: {line}")
        name, params, args = match.groups()
        param_text = tuple(part.strip() for part in params.split(",")) if params else ()
        qubits = tuple(int(ARG_RE.fullmatch(part.strip()).group(1))
                       for part in args.split(","))
        if any(q >= qubit_count for q in qubits):
            raise ValueError(f"qubit outside qreg: {line}")
        gates.append(Gate(name, param_text, qubits))
    if qubit_count is None:
        raise ValueError("QASM file has no qreg")
    return qubit_count, gates


def fuse(gates: list[Gate], k_max: int) -> list[Block]:
    blocks = []
    last = {}
    last_dense = {}
    for gate in gates:
        gate_qubits = set(gate.qubits)
        owners = {last[q].idx for q in gate.qubits if q in last}
        block = None
        if len(owners) == 1:
            owner = blocks[owners.pop()]
            if ((owner.diagonal and gate.diagonal) or
                    len(owner.qubits | gate_qubits) <= k_max):
                block = owner

        if block is None and gate.diagonal:
            barrier = max((last_dense[q].idx for q in gate.qubits
                           if q in last_dense), default=-1)
            block = max((candidate for candidate in blocks
                         if candidate.diagonal and candidate.idx > barrier),
                        key=lambda candidate: candidate.idx, default=None)

        if block is None:
            block = Block(len(blocks))
            blocks.append(block)
        block.append(gate)
        for q in gate.qubits:
            if q not in last or block.idx > last[q].idx:
                last[q] = block
            if not block.diagonal:
                last_dense[q] = block
    return blocks


def qasm_statement(gate: Gate, names: dict[int, str]) -> str:
    params = f"({','.join(gate.param_text)})" if gate.param_text else ""
    args = ",".join(names[q] for q in gate.qubits)
    return f"{gate.name}{params} {args};"


def write_qasm(output: Path, qubit_count: int, blocks: list[Block]) -> None:
    lines = ['OPENQASM 2.0;', 'include "qelib1.inc";', '']
    for block in blocks:
        qubits = sorted(block.qubits)
        names = {q: f"a{i}" for i, q in enumerate(qubits)}
        lines.append(f"gate fused_{block.idx} {','.join(names.values())} {{")
        lines.extend(f"  {qasm_statement(gate, names)}" for gate in block.gates)
        lines.extend(['}', ''])

    lines.append(f"qreg q[{qubit_count}];")
    for block in blocks:
        args = ','.join(f'q[{q}]' for q in sorted(block.qubits))
        lines.append(f'fused_{block.idx} {args};')
    output.write_text('\n'.join(lines) + '\n')


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('qasm', type=Path)
    parser.add_argument('-k', '--max-qubits', type=int, required=True)
    parser.add_argument('-o', '--output', type=Path)
    args = parser.parse_args()
    if args.max_qubits < 1:
        parser.error('k must be positive')
    output = args.output or args.qasm.with_name(
        f'{args.qasm.stem}_fused_k{args.max_qubits}.qasm')
    qubit_count, gates = read_qasm(args.qasm)
    if any(not gate.diagonal and len(gate.qubits) > args.max_qubits
           for gate in gates):
        parser.error('k must fit every non-diagonal input gate')
    blocks = fuse(gates, args.max_qubits)
    write_qasm(output, qubit_count, blocks)
    print(f'{len(gates)} gates -> {len(blocks)} blocks')
    print(f'QASM: {output}')


if __name__ == '__main__':
    main()
