// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <unordered_map>
#include <vector>
#include <string>
namespace PhobosSimulation {
struct WorldBlast {
    struct Rule {
        int targets{},houses{};
        bool full{},verses{};
        std::unordered_map<std::string,int> includes,excludes;
    };
    uint64_t world{};
    bool typed{};
    std::unordered_map<int,Rule> rules;
    std::unordered_map<uint64_t,std::string> types;
    std::vector<YR_TechnoRefV1> selection;
    std::vector<std::vector<YR_TechnoRefV1>> buckets;
    void reset(){rules.clear();types.clear();selection.clear();buckets.clear();typed=false;}
};
}
