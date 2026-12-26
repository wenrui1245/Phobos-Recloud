// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_actions_api.h"
#include "type_values.h"
#include <span>

namespace PhobosCargo {
bool Houses(const PhobosRules::Rules&,const char*,unsigned&);
struct Policy {
    int rate=0,cap=-1;
    unsigned targets=15,refunds=4,displayHouses=15;
    bool display=false;
    bool bySize=true,byCost=false,dontScore=false,refund=false,underEMP=false;
    double costFactor=1,refundFactor=1;
};
// Per-carrier elapsed simulation updates. The caller owns the timer and
// commits it before publishing a destructive request (which may re-enter).
struct Timer {int remaining=-1;};
bool Read(const PhobosRules::Rules&,Policy&);
enum class Step { Wait, Ready, Invalid };
Step Decide(const Policy&,Timer&,const YR_TechnoRefV1&,std::span<const YR_SeatInfoV1>,
            YR_CargoSettlementV1&) noexcept;
}
