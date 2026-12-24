// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <optional>
#include <unordered_map>
#include <vector>
namespace PhobosSimulation {
struct FlhRules {
    using Point=std::optional<YR_BPointV1>;
    struct Pair {Point base,elite;};
    struct Slot {Point fallback;std::vector<Pair> burst;};
    using Layout=std::unordered_map<unsigned,Slot>;
    std::unordered_map<uint64_t,Layout> types;
    uint64_t muzzle{};
    void reset(){types.clear();}
};
}
