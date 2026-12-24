// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include <algorithm>
#include <climits>

namespace PhobosAI {
// X094, X145, X146. The host owns node identity, legality, accounting,
// search position and progress. Inputs are discarded after each decision.
struct BasePlan {
    int adjacent=-1,campaign=-1,failures=8,radius=10,budget=128,retry=300;
    bool planner{},compact=true,fallback=true,dockGate=true;
    void bind(const PhobosRules::Rules& ai) {
        const auto read=[&](const char* key,int value){return ai.number(key,value,INT_MIN,INT_MAX);};
        adjacent=read("AIAdjacentMax",-1);
        campaign=read("AIAdjacentMax.Campaign",adjacent);
        failures=read("AI.BuildingPlacementFailureLimit",8);
        radius=std::clamp(read("AI.PlacementFallbackSearchRadius",10),1,32);
        budget=std::clamp(read("AI.BuildingPlanner.SearchBudget",128),16,512);
        retry=std::clamp(read("AI.BuildingPlanner.RetryDelay",300),30,3600);
        planner=ai.flag("AI.BuildingPlanner",0)!=0;
        compact=ai.flag("AI.BuildingPlanner.Compact",1)!=0;
        fallback=ai.flag("AI.PlacementFallbackSearch",1)!=0;
        dockGate=ai.flag("AI.AircraftDockGate",1)!=0;
    }
    // Match only unbuilt nodes. A known empty neighbourhood is different
    // from a host lacking distance facts entirely. Distance is cell spread.
    bool veto(bool campaignMode,bool unbuilt,bool known,int nearest) const noexcept {
        const int cap=campaignMode ? campaign:adjacent;
        return unbuilt && cap>=0 && known && (nearest==-1 || nearest>cap);
    }
    enum class Failure { Native, KeepPaid, DropExact, DeferDemand };
    Failure failure(int counted,bool ordinary,bool inLimbo,bool generated,bool waiting) const noexcept {
        if (!ordinary || !inLimbo || waiting || counted<0) return Failure::Native;
        const bool adaptive=generated && planner;
        if (!adaptive && failures<=0) return Failure::Native;
        if (counted<=(std::max)(1,failures)) return Failure::KeepPaid;
        return adaptive ? Failure::DeferDemand:Failure::DropExact;
    }
    struct Need {
        bool eligible,preferred,barracksFirst,firstBarracks,shortPower,recoverEconomy,
            firstFactory,firstRadar,firstTech;
    };
    // Feed existing candidates in original order and replace only on >.
    // No sort or second plan walk. Never rank scripted or ineligible work.
    int rank(const Need& n,bool generated) const noexcept {
        if (!planner || !generated || !n.eligible) return -1;
        if (n.preferred) return 2000;
        if (n.barracksFirst && n.firstBarracks) return 1100;
        if (n.shortPower) return 1000;
        if (n.recoverEconomy) return 900;
        if (n.firstBarracks) return 800;
        if (n.firstFactory) return 750;
        if (n.firstRadar) return 650;
        return n.firstTech ? 600:0;
    }
    bool retryDue(int now,int failedAt,bool rosterChanged,bool boundsChanged) const noexcept {
        return now>=0 && (rosterChanged || boundsChanged ||
            (failedAt>=0 && now>=failedAt && now-failedAt>=retry));
    }
};
}
