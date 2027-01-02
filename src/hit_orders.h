// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "scale_runtime.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
namespace PhobosSimulation {
struct HitOrders {
    struct Reflection {
        std::string name;
        unsigned kinds{},terrain{},houses=15;
        bool full{},shared{};
        int damage{};
        double chance{};
    };
    // Mix Detonate.cpp 184-188,337,363. Shared rolls precede local ones.
    // Shared crit comes first, per-target crit last. Actions keep their own order.
    struct Samples {
        bool critFirst;
        unsigned count{},shared{};
        double capturedChance{};
        bool hasCapturedChance{},reservedCritical{};
        void capture(double value,bool reserve) noexcept {
            capturedChance=value;hasCapturedChance=true;
            // BEGIN has already sampled this stable shared channel. Keep
            // it ahead of Return even when Crit is suppressed before hit().
            if (reserve && value>0.) {reservedCritical=true;critFirst=true;++count;++shared;}
        }
        bool hit(const YR_BEventV1& e,bool crit,bool reuse,double chance) noexcept {
            if (!(crit && reservedCritical)) {++count;shared+=reuse;}
            if (e.current!=YR_B_ROLLS_READY) return false;
            const auto& p=e.data.trigger_plan;
            const unsigned slot=crit && reservedCritical ? 0u : p.count==2 && crit!=critFirst ? 1u : 0u;
            return p.samples && slot<p.count && p.samples[slot]>=0. && p.samples[slot]<=1. &&
                p.samples[slot]<=chance;
        }
    };
    struct Rule {
        Reflection bounce;
        PhobosScale::Hit filter{};
        bool sell{},force{},pack{},attack{},real{},track{},ivan{};
        bool detonate=true,otherEffects=false,sharedCrit=true,sharedReturn=true,traction=false;
        bool orders() const {return track || ivan || sell || pack || attack || !bounce.name.empty();}
        int bypass{};
        std::vector<int> launch;
    };
    struct Crit {
        double chance{},above{},below{};
        std::string warhead;
        int damage{};
        bool full{},perTarget{},power{},suppress{},onTarget{},createAll{},pick{},detonate=true;
        int targets{},houses{};
        std::vector<std::string> active,animations;
    };
    struct Ability {unsigned immune{},boost{};double multiplier=1.;};
    std::unordered_map<int,Crit> crits;
    std::unordered_map<uint64_t,Ability> abilities;
    bool critInvalid{},hasBoost{};
    struct Detonation {std::string name;int damage;uint32_t action;};
    std::unordered_map<int,Detonation> detonations;
    struct Extra {int index,damage{};bool full{};PhobosScale::Hit filter{};};
    struct ExtraPlan {
        std::vector<Extra> rows;
        std::vector<YR_BExtraRowV1> entries;
        std::vector<uint32_t> weights;
        std::vector<double> rolls;
        std::vector<float> totals;
        YR_BExtraTotalsV1 view{};
        double chance=-1.;bool dummy{},advanced{};
    };
    std::unordered_map<int,ExtraPlan> extras;
    struct Shot {std::string name;unsigned kinds{},houses=15;int damage{};};
    struct Pair {Shot atVictim,atSource;};
    struct Death {int id,kind;YR_BKillV1 kill;YR_BHouseV1 owner;};
    std::unordered_map<int,Pair> pairs;
    std::unordered_map<uint64_t,std::unordered_set<std::string>> suppression;
    std::unordered_map<uint64_t,Death> pending;
    int frame=-1;
    uint64_t handler{},killed{},generation{},extraStage{};
    decltype(YR_BCritOperationsV1::set_critical_rule) criticalRules{};
    std::unordered_map<std::string,int> supers;
    std::unordered_map<int,Rule> rules;
    bool sharedCrit=true,sharedReturn=true;
    // Shared scratch. Enlarge at binding only, never while returning a row.
    std::vector<YR_BPayloadV1> actions=std::vector<YR_BPayloadV1>(YR_B_MAX_ACTIONS);
    void room(size_t n) { if (actions.size()<n) actions.resize(n); }
    void reset(){if(criticalRules && handler)criticalRules(handler,-1,0);supers.clear();rules.clear();pairs.clear();suppression.clear();pending.clear();frame=-1;generation=0;detonations.clear();extras.clear();crits.clear();abilities.clear();critInvalid=hasBoost=false;}
};
}
