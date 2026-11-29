// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// Derived from swarm-routing/AntHocNet core/src/pheromone_table.cpp
// (nextNeighborNode, nextHopDistribution) and core/src/pheromone_engine.cpp
// (evaporateAll) @ 78c4640 (MIT OR GPL-2.0-only). The det:: variants are
// new here (SWC-001, #113).
#include "swarm-selection.h"

#include <cmath>

namespace swarm::core {

namespace {

// The two powers the selection and the evaporation can use: the libm's (the
// unqualified functions, unchanged) and det::pow (the det:: variants).
struct LibmPow {
    double operator()(double x, double y) const { return std::pow(x, y); }
};
struct DetPow {
    double operator()(double x, double y) const { return det::pow(x, y); }
};

bool usable(double w) {
    return std::isfinite(w) && w > 0.0;
}

template <class Pow>
void weightsExcluding(std::span<const PheromoneTable::Entry> entries, double beta,
                      NodeAddress exclude, std::vector<WeightedHop>& out) {
    out.clear();
    double best = 0.0;
    for (const auto& e : entries) {
        if (e.neighbor != exclude && e.value > best) best = e.value;
    }
    if (best <= 0.0) return;
    for (const auto& e : entries) {
        if (e.neighbor == exclude || e.value <= 0.0) continue;
        out.push_back({e.neighbor, Pow{}(e.value / best, beta)});
    }
}

template <class Pow>
std::span<const WeightedHop> weightsInto(const PheromoneTable& table, NodeAddress dest, double beta,
                                         std::vector<WeightedHop>& out, NodeAddress exclude) {
    const auto entries = table.row(dest);
    weightsExcluding<Pow>(entries, beta, exclude, out);
    if (out.empty() && exclude != kInvalidAddress) {
        weightsExcluding<Pow>(entries, beta, kInvalidAddress, out);
    }
    return out;
}

template <class Pow>
std::vector<WeightedHop> distribution(const PheromoneTable& table, NodeAddress dest, double beta,
                                      NodeAddress exclude) {
    std::vector<WeightedHop> weights;
    weightsInto<Pow>(table, dest, beta, weights, exclude);
    double sum = 0.0;
    for (const auto& w : weights) {
        if (usable(w.weight)) sum += w.weight;
    }
    std::vector<WeightedHop> out;
    if (!usable(sum)) return out;
    for (const auto& w : weights) {
        if (usable(w.weight)) out.push_back({w.node, w.weight / sum});
    }
    return out;
}

template <class Pow> double evaporation(double retainPerInterval, Time elapsed, Time interval) {
    if (!(elapsed > 0.0) || !(interval > 0.0) ||
        !(retainPerInterval >= 0.0 && retainPerInterval <= 1.0)) {
        return 1.0;
    }
    return Pow{}(retainPerInterval, elapsed / interval);
}

}  // namespace

NodeAddress rouletteSelect(std::span<const WeightedHop> candidates, IRng& rng) {
    double sum = 0.0;
    for (const auto& c : candidates) {
        if (usable(c.weight)) sum += c.weight;
    }
    if (!usable(sum)) return kInvalidAddress;

    double r = rng.uniform() * sum;
    NodeAddress chosen = kInvalidAddress;
    for (const auto& c : candidates) {
        if (!usable(c.weight)) continue;
        chosen = c.node;
        r -= c.weight;
        if (r < 0.0) break;
    }
    // Rounding can leave r a hair above 0 after the last candidate; it then
    // keeps the last usable one, never an unusable one.
    return chosen;
}

std::span<const WeightedHop> selectionWeights(const PheromoneTable& table, NodeAddress dest,
                                              double beta, std::vector<WeightedHop>& out,
                                              NodeAddress exclude) {
    return weightsInto<LibmPow>(table, dest, beta, out, exclude);
}

std::vector<WeightedHop> selectionWeights(const PheromoneTable& table, NodeAddress dest,
                                          double beta, NodeAddress exclude) {
    std::vector<WeightedHop> out;
    weightsInto<LibmPow>(table, dest, beta, out, exclude);
    return out;
}

std::vector<WeightedHop> selectionDistribution(const PheromoneTable& table, NodeAddress dest,
                                               double beta, NodeAddress exclude) {
    return distribution<LibmPow>(table, dest, beta, exclude);
}

NodeAddress selectNextHop(const PheromoneTable& table, NodeAddress dest, double beta, IRng& rng,
                          NodeAddress exclude) {
    std::vector<WeightedHop> scratch;
    return selectNextHop(table, dest, beta, rng, scratch, exclude);
}

NodeAddress selectNextHop(const PheromoneTable& table, NodeAddress dest, double beta, IRng& rng,
                          std::vector<WeightedHop>& scratch, NodeAddress exclude) {
    return rouletteSelect(weightsInto<LibmPow>(table, dest, beta, scratch, exclude), rng);
}

double evaporationFactor(double retainPerInterval, Time elapsed, Time interval) {
    return evaporation<LibmPow>(retainPerInterval, elapsed, interval);
}

namespace det {

std::span<const WeightedHop> selectionWeights(const PheromoneTable& table, NodeAddress dest,
                                              double beta, std::vector<WeightedHop>& out,
                                              NodeAddress exclude) {
    return weightsInto<DetPow>(table, dest, beta, out, exclude);
}

std::vector<WeightedHop> selectionWeights(const PheromoneTable& table, NodeAddress dest,
                                          double beta, NodeAddress exclude) {
    std::vector<WeightedHop> out;
    weightsInto<DetPow>(table, dest, beta, out, exclude);
    return out;
}

std::vector<WeightedHop> selectionDistribution(const PheromoneTable& table, NodeAddress dest,
                                               double beta, NodeAddress exclude) {
    return distribution<DetPow>(table, dest, beta, exclude);
}

NodeAddress selectNextHop(const PheromoneTable& table, NodeAddress dest, double beta, IRng& rng,
                          NodeAddress exclude) {
    std::vector<WeightedHop> scratch;
    return det::selectNextHop(table, dest, beta, rng, scratch, exclude);
}

NodeAddress selectNextHop(const PheromoneTable& table, NodeAddress dest, double beta, IRng& rng,
                          std::vector<WeightedHop>& scratch, NodeAddress exclude) {
    return rouletteSelect(weightsInto<DetPow>(table, dest, beta, scratch, exclude), rng);
}

double evaporationFactor(double retainPerInterval, Time elapsed, Time interval) {
    return evaporation<DetPow>(retainPerInterval, elapsed, interval);
}

}  // namespace det

}  // namespace swarm::core
