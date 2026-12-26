// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "taunt_rules.h"
namespace PhobosTaunt {struct Rule;}
namespace PhobosTrails {struct Style;}
namespace PhobosAttach {
// The catalogue and the simulation manifest must identify the same provider.
inline constexpr uint64_t moduleKey=0x50484F424F533634ull;
inline constexpr uint64_t moduleConfig=0x000600360000007Bull;
const PhobosTaunt::Rule* Aura(const char* id) noexcept;
int Input(const YR_BEventV1& event,YR_BReplyV1& out) noexcept;
struct IconRange {
    double factor=1.,extra{};
    bool delayedArmor{};
    std::set<std::string,PhobosTaunt::Less> allow,deny;
};
const IconRange* IconPolicy(const char* id) noexcept;
bool Taunting() noexcept;
bool Scaling() noexcept;
bool Trails() noexcept;
const PhobosTrails::Style* Trail(const char* id) noexcept;
void Scale(const char* id,double& product,int& frames) noexcept;
int Change(const YR_BEventV1& event,YR_BReplyV1& out,const YR_BOperationsV1* ops) noexcept;
}
