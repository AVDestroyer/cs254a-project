#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

#include "subcircuit.h"
#include "../algorithms/qft/shared/gate_types.h"


namespace {

uint64_t mulSaturating(uint64_t a, uint64_t b) {
    if (a == 0 || b == 0) {
        return 0;
    }
    if (a > std::numeric_limits<uint64_t>::max() / b) {
        return std::numeric_limits<uint64_t>::max();
    }
    return a * b;
}

double no_error_probability(const Gate& gate, double single_error_rate,
                            double two_error_rate) {
    if (dynamic_cast<const UnitaryGate*>(&gate))
        throw std::runtime_error("noise planner requires the original gate order");
    if (dynamic_cast<const U1Gate*>(&gate) ||
        dynamic_cast<const U2Gate*>(&gate))
        return 1.0 - single_error_rate;
    if (dynamic_cast<const CXGate*>(&gate))
        return 1.0 - two_error_rate;
    throw std::runtime_error("unknown gate type in noise planner");
}

std::pair<uint64_t, double> firstCircNoisy(
    const gate_list_t& gates,
    uint64_t min_gates,
    double single_error_rate,
    double two_error_rate
) {
    uint64_t first_gates = std::min(static_cast<uint64_t>(gates.size() >> 1), min_gates);
    double no_error_prob = 1.0;
    for (uint64_t i = 0; i < first_gates; ++i)
        no_error_prob *= no_error_probability(*gates[i], single_error_rate,
                                              two_error_rate);
    return {first_gates, 1.0 - no_error_prob};
}

uint64_t minFirstShot(double p, uint64_t N) {
    constexpr double z = 2.576; // 99% confidence
    constexpr double e = 0.04;

    double shots = (z * z * p * (1.0 - p)) / (e * e);
    shots = shots / (1.0 + shots / static_cast<double>(N));

    // Guard against 0 to prevent division by zero in remaining_shots
    return std::max<uint64_t>(1, static_cast<uint64_t>(shots));
}

std::vector<uint64_t> remainingGates(
    uint64_t total_gates,
    uint64_t min_gates,
    uint64_t max_subcircs
) {
    std::vector<uint64_t> gates;
    if (max_subcircs <= 1) {
        return gates;
    }

    while (total_gates > 0 && gates.size() < max_subcircs - 1) {
        uint64_t chunk = std::min(total_gates, min_gates);
        gates.push_back(chunk);
        total_gates -= chunk;
    }

    if (total_gates > 0 && !gates.empty()) {
        uint64_t topup = total_gates / gates.size();
        total_gates -= gates.size() * topup;

        for (uint64_t& g : gates) {
            g += topup;
        }
        gates[0] += total_gates;
    }

    return gates;
}

uint64_t totalShots(const std::vector<uint64_t>& shots) {
    uint64_t product = 1;
    for (uint64_t s : shots) {
        product = mulSaturating(product, s);
    }
    return product;
}

size_t minIndex(const std::vector<uint64_t>& shots) {
    size_t best_idx = 0;
    uint64_t min_val = std::numeric_limits<uint64_t>::max();

    for (size_t i = 0; i < shots.size(); ++i) {
        uint64_t prod = 1;
        for (size_t j = 0; j < shots.size(); ++j) {
            if (i != j) {
                prod = mulSaturating(prod, shots[j]);
            }
        }
        if (prod < min_val) {
            min_val = prod;
            best_idx = i;
        }
    }

    return best_idx;
}

void adjustShots(std::vector<uint64_t>& shots, uint64_t target_total_shots) {
    while (totalShots(shots) < target_total_shots) {
        shots[minIndex(shots)] += 1;
    }
}

} // namespace

std::vector<SubcircuitConfig> computeSubcircuits(
    const gate_list_t& gates,
    uint64_t total_shots,
    double single_error_rate,
    double two_error_rate,
    uint64_t min_gates,
    uint64_t max_subcircs
) {
    if (gates.empty() || total_shots == 0 || max_subcircs == 0) {
        return {};
    }

    auto [first_gates, overall_error_rate] =
        firstCircNoisy(gates, min_gates, single_error_rate, two_error_rate);

    std::vector<uint64_t> subcirc_gates = {first_gates};
    std::vector<uint64_t> shots = {minFirstShot(overall_error_rate, total_shots)};

    double remaining_shots = static_cast<double>(total_shots) / static_cast<double>(shots[0]);

    uint64_t tree_cap = (remaining_shots >= 1.0)
        ? static_cast<uint64_t>(std::log2(remaining_shots)) + 1
        : 1;
    uint64_t effective_max_subcircs = std::min(max_subcircs, tree_cap);

    std::vector<uint64_t> rem_gates =
        remainingGates(gates.size() - subcirc_gates[0], min_gates, effective_max_subcircs);
    subcirc_gates.insert(subcirc_gates.end(), rem_gates.begin(), rem_gates.end());

    // Fallback when only a single subcircuit can be formed
    if (subcirc_gates.size() == 1) {
        return {{total_shots, static_cast<uint64_t>(gates.size())}};
    }

    size_t num_remaining = subcirc_gates.size() - 1;
    uint64_t init_rem_shots = std::min(
        static_cast<uint64_t>(std::pow(remaining_shots, 1.0 / static_cast<double>(num_remaining))),
        shots[0]
    );
    init_rem_shots = std::max<uint64_t>(1, init_rem_shots);

    for (size_t i = 0; i < num_remaining; ++i) {
        shots.push_back(init_rem_shots);
    }

    size_t index = 1;
    while (totalShots(shots) < total_shots) {
        shots[index] += 1;

        if (totalShots(shots) >= total_shots) {
            shots[index] -= 1;
            adjustShots(shots, total_shots);
            break;
        }

        ++index;

        if (index == shots.size()) {
            index = (shots[0] <= shots[1]) ? 0 : 1;
        }
    }

    std::vector<SubcircuitConfig> result;
    result.reserve(subcirc_gates.size());
    for (size_t i = 0; i < subcirc_gates.size(); ++i) {
        result.push_back({shots[i], subcirc_gates[i]});
    }

    return result;
}
