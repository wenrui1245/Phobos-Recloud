// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "impact_interval.h"
#include <unordered_map>
#include <vector>
#include <climits>

namespace PhobosSimulation {
struct ImpactOptions {
    struct List {
        std::vector<int32_t> ids;
        int lo=-1,hi=-1,interval{};
        bool all{},random{},inherit{};
    };
    struct Rule {
        List land,water,debris;
        std::vector<YR_BFragmentRangeV1> voxels;
        int depth=INT_MIN,limit=-1;
        bool local{},dry{},zero{},ignoreShips{};
    };
    uint64_t impact{},flash{};
    std::unordered_map<int,Rule> rules;
    YR_BImpactStyleV1 reply{};
    ImpactInterval counters;
    int longest{};
    List splash;
    bool loadedSplash{};
    void resetRules(){rules.clear();reply={};longest=0;splash.ids.clear();loadedSplash=false;}
    void reset(){resetRules();counters.clear();}
};
}
