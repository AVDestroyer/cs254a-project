import ast
import math
import operator
import re
import sys

GATE_RE = re.compile(r"^(u1|u2|cx)(?:\(([^)]+)\))?\s+(.+);$")
ARG_RE = re.compile(r"q\[(\d+)\]")

BIN_OPS = {
    ast.Add: operator.add,
    ast.Sub: operator.sub,
    ast.Mult: operator.mul,
    ast.Div: operator.truediv,
}
UNARY_OPS = {
    ast.UAdd: operator.pos,
    ast.USub: operator.neg,
}


def eval_param(expr: str) -> float:
    def _eval(node):
        if isinstance(node, ast.Constant):
            return float(node.value)
        if isinstance(node, ast.Name) and node.id == "pi":
            return math.pi
        if isinstance(node, ast.UnaryOp):
            return UNARY_OPS[type(node.op)](_eval(node.operand))
        if isinstance(node, ast.BinOp):
            return BIN_OPS[type(node.op)](_eval(node.left), _eval(node.right))
        raise ValueError(f"Unsupported expression: {expr}")

    return _eval(ast.parse(expr.strip(), mode="eval").body)


def parse_qasm(path: str) -> None:
    entries = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith(("OPENQASM", "include", "qreg")):
                continue

            name, params_str, args_str = GATE_RE.fullmatch(line).groups()
            params = [eval_param(p) for p in params_str.split(",")] if params_str else []
            args = [int(ARG_RE.fullmatch(a.strip()).group(1)) for a in args_str.split(",")]

            gate_class = {"u1": "U1Gate", "u2": "U2Gate", "cx": "CXGate"}[name]
            constructor_args = ", ".join(repr(value) for value in params + args)
            entries.append(
                f"gates.push_back(std::make_unique<{gate_class}>({constructor_args}));"
            )

    print("gate_list_t gates;")
    print("\n".join(entries))


if __name__ == "__main__":
    parse_qasm(sys.argv[1])