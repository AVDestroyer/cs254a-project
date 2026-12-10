#include "qasm_loader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <memory>
#include <regex>
#include <sstream>
#include <stdexcept>

namespace {

std::string trim(const std::string& text) {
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

std::vector<std::uint32_t> physical_args(const std::string& args,
                                          std::uint32_t qubit_count) {
    static const std::regex qubit(R"(^q\[(\d+)\]$)");
    std::vector<std::uint32_t> result;
    std::smatch parts;
    for (const auto& arg : split_args(args)) {
        if (!std::regex_match(arg, parts, qubit))
            throw std::invalid_argument("invalid qubit argument: " + arg);
        const auto index = std::stoul(parts[1]);
        if (index >= qubit_count)
            throw std::out_of_range("gate refers to a qubit outside qreg");
        result.push_back(static_cast<std::uint32_t>(index));
    }
    return result;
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

} // namespace

QasmCircuit load_qasm(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open QASM circuit: " + path);

    static const std::regex register_line(R"(^qreg\s+q\[(\d+)\];$)");
    static const std::regex primitive_line(
        R"(^(u1|u2|cx)(?:\(([^)]+)\))?\s+(.+);$)");
    QasmCircuit circuit;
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

        if (std::regex_match(line, parts, register_line)) {
            if (circuit.qubits != 0) throw std::runtime_error("duplicate qreg");
            circuit.qubits = static_cast<std::uint32_t>(std::stoul(parts[1]));
        } else if (circuit.qubits != 0 &&
                   std::regex_match(line, parts, primitive_line)) {
            std::vector<double> params;
            if (parts[2].matched)
                for (const auto& param : split_args(parts[2]))
                    params.push_back(parse_angle(param));
            circuit.gates.push_back(make_primitive(
                parts[1], params, physical_args(parts[3], circuit.qubits)));
        } else {
            throw std::runtime_error("unsupported QASM instruction at line " +
                                     std::to_string(line_number));
        }
    }
    if (circuit.qubits == 0) throw std::runtime_error("QASM circuit has no qreg");
    return circuit;
}
