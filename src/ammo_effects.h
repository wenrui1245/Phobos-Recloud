// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "scale_runtime.h"
#include <unordered_map>
namespace PhobosSimulation {
struct AmmoEffects {
    struct Rule {
        PhobosScale::Hit filter{};
        int change{};
        bool cylinder{},underground{},detonate{};
    };
    uint64_t field{},direct{},depth{};
    std::unordered_map<int,Rule> rules;
    void reset(){rules.clear();}
};
}
