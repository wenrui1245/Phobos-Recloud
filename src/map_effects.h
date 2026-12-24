// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <unordered_map>
#include <vector>
namespace PhobosSimulation {
struct MapEffects {
    struct Choice { float end; int type; };
    struct Rule {
        YR_BMapChangeV1 defaults{sizeof(YR_BMapChangeV1),-1,-1,-1,-1,-1,-1};
        std::vector<Choice> crates;
        int shape{};
        bool reduce{};
    };
    std::unordered_map<int,Rule> rules;
    uint64_t map{},shape{};
    YR_BMapChangeV1 reply{};
    void reset(){rules.clear();reply={};}
};
}
