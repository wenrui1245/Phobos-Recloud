// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "yrpp_a_actions_api.h"
#include "scale_runtime.h"
#include <vector>
#include <unordered_map>
namespace PhobosSimulation {
struct CarrierHit {
    struct Protection {
        int level{};
        double pass=1.,fatal=1.,damage=1.;
    };
    struct Attack {
        Protection profile;
        PhobosScale::Hit filter;
        bool all{};
    };
    uint64_t seat{},jet{};
    int standard=10;
    std::unordered_map<uint64_t,Protection> defense;
    std::unordered_map<int,Attack> attacks;
    std::unordered_map<int,YR_BJetV1> jets;
    YR_BJetV1 reply{};
    std::vector<YR_SeatInfoV1> manifest;
    std::vector<YR_TechnoRefV1> selection;
    void reset(){attacks.clear();jets.clear();reply={};}
    Protection get(const YR_TechnoRefV1& t,int index) const {
        auto it=defense.find(uint64_t(index)*4+t.kind);
        return it==defense.end() ? Protection{standard} : it->second;
    }
};
}
