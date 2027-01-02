// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "yrpp_b_api.h"
#include <climits>
#include <unordered_map>
#include <unordered_set>

namespace PhobosSimulation {
// One immutable profile per opted-in type. Nested hits use their event's
// source/victim snapshot, never a cached attacker or a current global hit.
struct WarheadPolicy {
    struct Side {
        double normal=1.,berserk=1.,friendly=1.,friendlyBerserk=1.;
        void read(const PhobosRules::Rules& wh,const PhobosRules::Rules& combat,
                  const char* base,const char* angry,const char* noEnemy) {
            const double d=combat.real(base,1.,0.,1.e8);
            const double f=noEnemy ? combat.real(noEnemy,d,0.,1.e8) : d;
            normal=wh.real(base,d,0.,1.e8);
            friendly=wh.real(base,f,0.,1.e8);
            berserk=wh.real(angry,combat.real(angry,d,0.,1.e8),0.,1.e8);
            friendlyBerserk=wh.real(angry,combat.real(angry,f,0.,1.e8),0.,1.e8);
        }
        bool modified() const {return normal!=1. || friendly!=1. || berserk!=1. || friendlyBerserk!=1.;}
        double get(bool enemies,bool angry) const {
            return enemies ? (angry ? berserk : normal) : (angry ? friendlyBerserk : friendly);
        }
    };
    struct Rule {
        double above{},below=1.,source{},target{},rock=1.;
        int snap=-1,temporal{},amplitude=INT_MIN;
        bool merge{},invoker{},reverse{},ignore{},harmless=true,neutral=true,scale{};
        int ranks=7;
        Side owner,allies,enemies;
        bool denies(const YR_BEventV1& e) const {
            const auto& h=e.data.hit_policy;
            // Mix Hooks.ReceiveDamage checks this before IgnoreDefenses.
            // The same rank mask gates impact effects and parent shrapnel.
            if (unsigned(h.rank)<3 && !(ranks & (1<<h.rank))) return true;
            if (invoker && (e.actor.registration ? (bool(h.self)==reverse) : ignore)) return true;
            // Area effects use CanTargetHouse only when a source house exists.
            // Pure damage still rejects harmless victims even without a house.
            if (e.kind==YR_B_POLICY_AREA)
                return !harmless && h.harmless && e.owner.generation && e.owner.slot>=0 && e.owner.id>=0;
            if ((e.kind!=YR_B_POLICY_EFFECTS || (e.owner.generation && e.owner.slot>=0 && e.owner.id>=0)) &&
                ((!harmless && h.harmless) || (!neutral && h.neutral))) return true;
            if (h.maximum>0 && (above>0. || below<1.)) {
                const double hp=double(h.health)/h.maximum;
                if ((hp>0. ? hp<=above : hp<above) || hp>below) return true;
            }
            return false;
        }
        double houseMultiplier(const YR_BEventV1& e) const {
            const auto& h=e.data.hit_policy;
            const auto& side=h.relation==1 ? owner : h.relation==2 ? allies : enemies;
            return side.get(h.affects_enemies!=0,e.actor.registration && h.berserk);
        }
        double multiplier(const YR_BEventV1& e) const {
            const auto& h=e.data.hit_policy;
            double m=1.;
            if (e.actor.registration && h.source_maximum>0) m+=source*(double(h.source_health)/h.source_maximum);
            if (h.maximum>0) m+=target*(double(h.health)/h.maximum);
            return m*houseMultiplier(e);
        }
    };
    std::unordered_map<int,Rule> rules;
    std::unordered_map<int,bool> signedExceptions;
    std::unordered_set<int> nonprovocative;
    uint64_t temporal{},rock{},signedArmor{};
    bool negative{};
    void reset() {rules.clear();signedExceptions.clear();nonprovocative.clear();negative=false;}
    void bind(const PhobosRules::Rules& wh,const PhobosRules::Rules& combat,int id,int ranks=7) {
        Rule r;
        if (wh.flag("Nonprovocative",0)) nonprovocative.insert(id);
        if (signedArmor) {
            const bool enabled=wh.flag("ApplyModifiersOnNegativeDamage",negative)!=0;
            if (enabled!=negative) signedExceptions.emplace(id,enabled);
        }
        auto flag=[&](const char* key,int fallback=0) {return wh.flag(key,combat.flag(key,fallback))!=0;};
        if (flag("Temporal.ApplyVersus")) r.temporal|=YR_B_WARP_VERSUS;
        if (flag("Temporal.ApplyMultiplier")) r.temporal|=YR_B_WARP_MULTIPLIERS;
        r.ranks=ranks;
        r.merge=flag("MergeBuildingDamage");
        if (wh.flag("NoCellSpread",0)) r.snap=int(256.*wh.real("NoCellSpread_SnapDistance",.5,0.,8388607.));
        r.invoker=wh.flag("AffectsInvokerOnly",0)!=0;
        r.reverse=wh.flag("AffectsInvokerOnly.Reverse",0)!=0;
        r.ignore=flag("AffectsInvokerOnly.IgnoreInvokerState",1);
        r.harmless=wh.flag("AffectsHarmless",1)!=0;
        r.neutral=wh.flag("AffectsNeutral",1)!=0;
        r.above=wh.real("AffectsAbovePercent",0.,0.,1.);
        r.below=wh.real("AffectsBelowPercent",1.,0.,1.);
        r.rock=wh.real("Rocker.AmplitudeMultiplier",1.,0.,1.e8);
        r.amplitude=wh.number("Rocker.AmplitudeOverride",INT_MIN,0,INT_MAX);
        r.source=wh.real("DamageSourceHealthMultiplier",0.,-1.e8,1.e8);
        r.target=wh.real("DamageTargetHealthMultiplier",0.,-1.e8,1.e8);
        r.owner.read(wh,combat,"DamageOwnerMultiplier","DamageOwnerMultiplier.Berzerk","DamageOwnerMultiplier.NotAffectsEnemies");
        r.allies.read(wh,combat,"DamageAlliesMultiplier","DamageAlliesMultiplier.Berzerk","DamageAlliesMultiplier.NotAffectsEnemies");
        r.enemies.read(wh,combat,"DamageEnemiesMultiplier","DamageEnemiesMultiplier.Berzerk",nullptr);
        r.scale=r.source || r.target || r.owner.modified() || r.allies.modified() || r.enemies.modified();
        if (r.ranks!=7 || r.merge || r.invoker || r.temporal || r.snap>=0 || !r.harmless || !r.neutral ||
            r.rock!=1. || r.amplitude!=INT_MIN || r.above>0. || r.below<1. || r.scale)
            rules.emplace(id,r);
    }
};
}
