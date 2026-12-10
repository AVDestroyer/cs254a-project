#include "qasm_loader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <memory>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace {

struct GateSpec {
    std::string name;
    std::vector<double> params;
    std::vector<std::string> arguments;
};
struct GateDefinition {
    std::vector<std::string> arguments;
    std::vector<GateSpec> body;
};

std::string trim(std::string text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::vector<std::string> split_args(const std::string& text) {
    std::vector<std::string> result;
    std::stringstream stream(text);
    std::string item;
    while (std::getline(stream, item, ',')) result.push_back(trim(item));
    return result;
}

double parse_angle(std::string expression) {
    expression.erase(std::remove_if(expression.begin(), expression.end(),
        [](unsigned char ch) { return std::isspace(ch); }), expression.end());
    static const std::regex pi_expression(
        R"(^([+-]?)(?:(\d+(?:\.\d+)?)\*)?pi(?:/(\d+(?:\.\d+)?))?$)");
    std::smatch parts;
    if (std::regex_match(expression, parts, pi_expression)) {
        const double sign = parts[1] == "-" ? -1.0 : 1.0;
        const double factor = parts[2].matched ? std::stod(parts[2]) : 1.0;
        const double divisor = parts[3].matched ? std::stod(parts[3]) : 1.0;
        return sign * factor * std::acos(-1.0) / divisor;
    }
    std::size_t consumed = 0;
    const double value = std::stod(expression, &consumed);
    if (consumed != expression.size())
        throw std::invalid_argument("unsupported gate angle: " + expression);
    return value;
}

GateSpec parse_spec(const std::smatch& parts, bool formal_arguments) {
    GateSpec spec{parts[1], {}, split_args(parts[3])};
    if (parts[2].matched) {
        for (const auto& param : split_args(parts[2]))
            spec.params.push_back(parse_angle(param));
    }
    if (formal_arguments) {
        static const std::regex identifier(R"(^[A-Za-z_]\w*$)");
        for (const auto& arg : spec.arguments)
            if (!std::regex_match(arg, identifier))
                throw std::invalid_argument("invalid formal gate argument: " + arg);
    }
    return spec;
}

gate_ptr make_primitive(const std::string& name,
                        const std::vector<double>& params,
                        const std::vector<std::uint32_t>& qubits) {
    if (name == "u1" && params.size() == 1 && qubits.size() == 1)
        return std::make_unique<U1Gate>(params[0], qubits[0]);
    if (name == "u2" && params.size() == 2 && qubits.size() == 1)
        return std::make_unique<U2Gate>(params[0], params[1], qubits[0]);
    if (name == "cx" && params.empty() && qubits.size() == 2 &&
        qubits[0] != qubits[1])
        return std::make_unique<CXGate>(qubits[0], qubits[1]);
    throw std::invalid_argument("unsupported primitive gate: " + name);
}

std::vector<std::uint32_t> physical_args(const std::vector<std::string>& args,
                                          std::uint32_t qubit_count) {
    static const std::regex qubit(R"(^q\[(\d+)\]$)");
    std::vector<std::uint32_t> result;
    std::smatch parts;
    for (const auto& arg : args) {
        if (!std::regex_match(arg, parts, qubit))
            throw std::invalid_argument("invalid qubit argument: " + arg);
        const auto index = std::stoul(parts[1]);
        if (index >= qubit_count)
            throw std::out_of_range("gate refers to a qubit outside qreg");
        result.push_back(static_cast<std::uint32_t>(index));
    }
    return result;
}

std::vector<std::uint32_t> mapped_args(
    const GateSpec& spec, const GateDefinition& definition,
    const std::vector<std::uint32_t>& call_qubits) {
    std::vector<std::uint32_t> result;
    for (const auto& argument : spec.arguments) {
        const auto found = std::find(definition.arguments.begin(),
                                     definition.arguments.end(), argument);
        if (found == definition.arguments.end())
            throw std::invalid_argument("unknown formal qubit: " + argument);
        result.push_back(call_qubits[found - definition.arguments.begin()]);
    }
    return result;
}

unitary_t definition_matrix(const GateDefinition& definition) {
    const std::size_t dimension = std::size_t{1} << definition.arguments.size();
    unitary_t matrix(dimension, state_t(dimension, {0.0, 0.0}));
    std::vector<std::uint32_t> local_qubits(definition.arguments.size());
    for (std::size_t i = 0; i < local_qubits.size(); ++i)
        local_qubits[i] = static_cast<std::uint32_t>(i);
    for (std::size_t column = 0; column < dimension; ++column) {
        state_t basis(dimension, {0.0, 0.0});
        basis[column] = {1.0, 0.0};
        for (const auto& spec : definition.body) {
            auto gate = make_primitive(spec.name, spec.params,
                                       mapped_args(spec, definition, local_qubits));
            gate->apply(basis);
        }
        for (std::size_t row = 0; row < dimension; ++row)
            matrix[row][column] = basis[row];
    }
    return matrix;
}

state_t definition_diagonal(const GateDefinition& definition) {
    const std::size_t dimension = std::size_t{1} << definition.arguments.size();
    state_t diagonal(dimension, {1.0, 0.0});
    std::vector<std::uint32_t> local_qubits(definition.arguments.size());
    for (std::size_t i = 0; i < local_qubits.size(); ++i)
        local_qubits[i] = static_cast<std::uint32_t>(i);
    for (const auto& spec : definition.body) {
        const auto targets = mapped_args(spec, definition, local_qubits);
        if (spec.name != "u1" || spec.params.size() != 1 || targets.size() != 1)
            throw std::invalid_argument("invalid diagonal gate definition");
        const complex_t phase{std::cos(spec.params[0]), std::sin(spec.params[0])};
        for (std::size_t index = 0; index < dimension; ++index) {
            if ((index & (std::size_t{1} << targets[0])) == 0) continue;
            const auto value = diagonal[index];
            diagonal[index] = {
                phase.real * value.real - phase.imag * value.imag,
                phase.real * value.imag + phase.imag * value.real
            };
        }
    }
    return diagonal;
}

} // namespace

QasmCircuit load_qasm(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open QASM circuit: " + path);

    static const std::regex register_line(R"(^qreg\s+q\[(\d+)\];$)");
    static const std::regex definition_line(
        R"(^gate\s+([A-Za-z_]\w*)\s+([A-Za-z_]\w*(?:\s*,\s*[A-Za-z_]\w*)*)\s*\{$)");
    static const std::regex primitive_line(
        R"(^(u1|u2|cx)(?:\(([^)]+)\))?\s+(.+);$)");
    static const std::regex call_line(R"(^([A-Za-z_]\w*)\s+(.+);$)");

    QasmCircuit circuit;
    std::unordered_map<std::string, GateDefinition> definitions;
    GateDefinition pending;
    std::string pending_name;
    std::string line;
    std::smatch parts;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        const auto comment = line.find("//");
        if (comment != std::string::npos) line.erase(comment);
        line = trim(line);
        if (line.empty() || line == "OPENQASM 2.0;" ||
            line == "include \"qelib1.inc\";") continue;

        if (!pending_name.empty()) {
            if (line == "}") {
                definitions.emplace(pending_name, std::move(pending));
                pending = {};
                pending_name.clear();
            } else if (std::regex_match(line, parts, primitive_line)) {
                pending.body.push_back(parse_spec(parts, true));
            } else {
                throw std::runtime_error("unsupported gate body at line " +
                                         std::to_string(line_number));
            }
        } else if (std::regex_match(line, parts, definition_line)) {
            pending_name = parts[1];
            if (definitions.count(pending_name))
                throw std::runtime_error("duplicate gate definition: " + pending_name);
            pending.arguments = split_args(parts[2]);
        } else if (std::regex_match(line, parts, register_line)) {
            if (circuit.qubits != 0) throw std::runtime_error("duplicate qreg");
            circuit.qubits = static_cast<std::uint32_t>(std::stoul(parts[1]));
        } else if (circuit.qubits == 0) {
            throw std::runtime_error("qreg must precede gate calls");
        } else if (std::regex_match(line, parts, primitive_line)) {
            const auto spec = parse_spec(parts, false);
            circuit.gates.push_back(make_primitive(
                spec.name, spec.params, physical_args(spec.arguments, circuit.qubits)));
        } else if (std::regex_match(line, parts, call_line)) {
            const std::string name = parts[1];
            const auto found = definitions.find(name);
            if (found == definitions.end())
                throw std::runtime_error("unknown gate: " + name);
            const auto qubits = physical_args(split_args(parts[2]), circuit.qubits);
            const auto& definition = found->second;
            if (qubits.size() != definition.arguments.size())
                throw std::runtime_error("wrong argument count for " + name);
            gate_list_t components;
            components.reserve(definition.body.size());
            for (const auto& spec : definition.body)
                components.push_back(make_primitive(
                    spec.name, spec.params,
                    mapped_args(spec, definition, qubits)));
            const bool diagonal = std::all_of(
                definition.body.begin(), definition.body.end(),
                [](const GateSpec& gate) { return gate.name == "u1"; });
            if (diagonal)
                circuit.gates.push_back(std::make_unique<UnitaryGate>(
                    definition_diagonal(definition), qubits,
                    std::move(components)));
            else
                circuit.gates.push_back(std::make_unique<UnitaryGate>(
                    definition_matrix(definition), qubits,
                    std::move(components)));
        } else {
            throw std::runtime_error("unsupported QASM instruction at line " +
                                     std::to_string(line_number));
        }
    }
    if (!pending_name.empty()) throw std::runtime_error("unclosed gate definition");
    if (circuit.qubits == 0) throw std::runtime_error("QASM circuit has no qreg");
    return circuit;
}
