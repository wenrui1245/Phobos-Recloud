// SPDX-License-Identifier: GPL-3.0-or-later
#include "return_warhead.inc"
#include "kill_weapon.inc"
// Mix WarheadType/Body.cpp, PossibleCellSpreadDetonate. The host contributes
// the already resolved shield and AE lists. A lone RestartTimer is absent.
static bool OtherDetonationEffects(const Rules& c) {
    const auto named=[&](const char* key) {
        char name[512]{};
        return c.text(key,name)==Result::Applied && *name && _stricmp(name,"none") && _stricmp(name,"<none>");
    };
    return (c.number("VoxelScale.Duration",0,0,INT_MAX)>0 && c.real("VoxelScale.Factor",1.,0.,DBL_MAX)<1.) ||
        (c.number("SHPScale.Duration",0,0,INT_MAX)>0 && c.real("SHPScale.Factor",1.,0.,DBL_MAX)<1.) ||
        (named("DeathWeapon.Replace") && c.number("DeathWeapon.Replace.Duration",-1,INT_MIN,INT_MAX)!=0) ||
        c.flag("RemoveDisguise",0) || c.flag("RemoveMindControl",0) ||
        named("AttachmentTransform0.Types") || named("AttachmentTransform.Types") ||
        named("Convert.To") || named("Convert0.To") || c.flag("ChangeOwner",0) ||
        c.flag("ReverseEngineer",0) || c.flag("ForceTrack",0) ||
        c.number("PenetratesTransport.Level",0,0,INT_MAX)>0 || c.flag("KnockUp",0) ||
        c.number("Ammo",0,INT_MIN,INT_MAX) || c.flag("IvanBomb.Detonate",0);
}
void BindHitOrders(State& s,const Rules& c,int index) {
    auto& h=s.hitOrders;
    if (!h.handler) return;
    Revenge::Suppress(s,c,index);
    HitOrders::Rule r;
    const Rules defaults{c.ini,"CombatDamage"};
    h.sharedCrit=!defaults.flag("Crit.ApplyChancePerTarget",0);
    h.sharedReturn=!defaults.flag("ReturnWarhead.ApplyChancePerTarget",0);
    r.sharedCrit=!c.flag("Crit.ApplyChancePerTarget",!h.sharedCrit);
    r.sharedReturn=!c.flag("ReturnWarhead.ApplyChancePerTarget",!h.sharedReturn);
    r.detonate=c.flag("ApplyPerTargetEffectsOnDetonate",defaults.flag("ApplyPerTargetEffectsOnDetonate",1))!=0;
    // Like ValueableIdxVector, keep the valid IDs in authored order.
    if (SuperPlans::list(c,"LaunchSW",[&](auto v,unsigned) {
        const auto it=h.supers.find(Fold(v));
        if (it!=h.supers.end() && it->second>=0) r.launch.push_back(it->second);
        return true;
    })!=Result::Applied) r.launch.clear();
    h.room(r.launch.size());
    if (!r.launch.empty()) {
        r.real=c.flag("LaunchSW.RealLaunch",1)!=0;
        r.bypass=(c.flag("LaunchSW.IgnoreInhibitors",0) ? YR_B_IGNORE_INHIBITORS : 0) |
            (c.flag("LaunchSW.IgnoreDesignators",1) ? YR_B_IGNORE_DESIGNATORS : 0);
    }
    r.sell=c.flag("BuildingSell",0)!=0;
    r.force=r.sell && c.flag("BuildingSell.IgnoreUnsellable",0);
    r.pack=!r.sell && c.flag("BuildingUndeploy",0) && !c.flag("BuildingUndeploy.Leave",0);
    r.track=c.flag("ForceTrack",0)!=0;
    r.ivan=c.flag("IvanBomb.Detonate",0)!=0;
    r.attack=c.flag("Taunt",0)!=0;
    CriticalHit::bind(h,c,index);
    if (r.track || r.ivan || r.sell || r.pack || r.attack || h.crits.count(index)) {
        if (!ReadAffect(c,r.filter)) {r.track=r.ivan=r.sell=r.pack=r.attack=false;h.crits.erase(index);}
    }
    BindReturnWarhead(c,r);
    r.traction=c.flag("Traction",0)!=0;
    r.otherEffects=r.detonate && (r.orders() || r.traction || OtherDetonationEffects(c));
    BindKillWeapons(h,c,index);
    if (h.criticalRules) {
        const auto crit=h.crits.find(index);
        const unsigned mode=crit!=h.crits.end() || r.otherEffects || r.orders() ? (r.detonate ? 1u : 2u) : 0u;
        h.criticalRules(h.handler,index,mode | (crit!=h.crits.end() && crit->second.power && r.detonate ? 4u : 0u));
    }
    if (r.orders() || r.otherEffects || !r.launch.empty() || h.crits.count(index) ||
        r.sharedCrit!=h.sharedCrit || r.sharedReturn!=h.sharedReturn) h.rules.emplace(index,std::move(r));
}
int32_t __cdecl HitOrderDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_TRIGGER_PLAN) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (e->kind==YR_B_AFTER_SHOT) return Shots::After(s,*e,*out);
    if (e->kind==YR_B_AFTER_SUPER) return AfterSuper(s,*e,*out);
    const bool early=e->kind==YR_B_HIT_ORDERS;
    if (!early && e->kind!=YR_B_BEFORE_HIT && e->kind!=YR_B_AFTER_IMPACT && e->kind!=YR_B_AFTER_KILL) return YR_B_PASS;
    auto& h=s.hitOrders;
    const auto& p=e->data.trigger_plan;
    out->vz=YR_B_WIDE;
    if (e->kind==YR_B_AFTER_KILL) {
        // Mix Hooks.ReceiveDamage.cpp 391-394. One result: victim, firer,
        // then the victim's retaliation. The host copies it before dispatch.
        if (h.pending.empty() && s.revenge.pending.empty()) return YR_B_PASS;
        unsigned count=0;
        const auto generation=e->owner.generation ? e->owner.generation : e->target.generation;
        const int wh=generation && p.warhead>=0 && s.ops && s.ops->asset
            ? s.ops->asset(generation,YR_TYPE_WARHEAD,nullptr,p.warhead) : -1;
        if (s.strikeReady && wh>=0 && !h.pending.empty() && KillOrders(s,*e,*out,wh)==YR_B_SET)
            count=out->count;
        if (count<YR_B_MAX_ACTIONS && !s.revenge.pending.empty() &&
            Revenge::Fire(s,*e,wh,h.actions[count])==YR_B_SET) ++count;
        if (!count) return YR_B_PASS;
        out->actions=h.actions.data();out->count=count;return YR_B_SET;
    }
    if (!s.strikeReady || p.warhead<0 || !s.ops || !s.ops->asset ||
        (h.rules.empty() && !(p.flags&YR_B_BLAST_EFFECTS) && (e->kind!=YR_B_AFTER_IMPACT || h.extras.empty()))) return YR_B_PASS;
    const auto gen=e->owner.generation ? e->owner.generation : e->target.generation;
    if (!gen) return YR_B_PASS;
    const int id=s.ops->asset(gen,YR_TYPE_WARHEAD,nullptr,p.warhead);
    const auto it=h.rules.find(id);
    if (id<0) return YR_B_PASS;
    unsigned n=0;
    auto append=[&](unsigned action)->YR_BPayloadV1& {
        auto& a=h.actions[n++];
        a={sizeof(a),action};return a;
    };
    if (s.critOps && (p.flags&YR_B_CRIT_BEGIN)) {
        const auto crit=h.crits.find(id);
        const auto* rule=it==h.rules.end() ? nullptr : &it->second;
        HitOrders::Samples rolls{rule ? rule->sharedCrit : h.sharedCrit};
        if (crit!=h.crits.end()) CriticalHit::begin(s,*e,id,crit->second,rolls,n);
        if (p.flags&YR_B_PHASED_HIT) {
            // Detonate.cpp 181-188. Reserve both shared channels in source
            // order, even for an empty radius or absent Crit/Return payload.
            const bool other=rule && rule->otherEffects;
            if (!n && !(p.flags&YR_B_BLAST_EFFECTS) && !other) return YR_B_PASS;
            if (!n) append(YR_B_CRIT_CONTEXT);
            auto& context=h.actions[n-1];
            if (other) context.index|=YR_B_CONTEXT_EFFECTS;
            if (other && rule->traction) context.index|=YR_B_CONTEXT_TRACTION;
            // DetonateOnOneUnit processes passengers after orders but before
            // shield changes, AE and critical hits, even without a return WH.
            if (rule && rule->detonate && (rule->orders() || s.carrierHit.attacks.contains(id)))
                context.index|=YR_B_CONTEXT_ORDERS;
            if ((p.flags&YR_B_BLAST_EFFECTS) || other || context.vx>0.)
                rolls.count=rolls.shared=unsigned(rolls.critFirst)+unsigned(rule ? rule->sharedReturn : h.sharedReturn);
        } else if (n && !(p.flags&YR_B_CRIT_ONLY) && rule && !rule->bounce.name.empty() && rule->bounce.shared)
            rolls.hit(*e,false,true,it->second.bounce.chance);
        if (rolls.count && e->current!=YR_B_ROLLS_READY) {
            out->value=YR_B_REQUEST_ROLLS;out->count=rolls.count;out->dx=(1u<<rolls.shared)-1;return YR_B_STOP;
        }
        if (!n) return YR_B_PASS;
        out->actions=h.actions.data();out->count=n;return YR_B_SET;
    }
    if (e->kind==YR_B_AFTER_IMPACT) {
        if (!e->owner.generation || e->owner.id<0 || e->owner.slot<0) return YR_B_PASS;
        // Each listed launch is a distinct command. Preserve duplicates,
        // order and per-command native affordability checks.
        if (it!=h.rules.end()) for (int sw:it->second.launch) {
            const auto& r=it->second;
            auto& a=append(r.real ? YR_B_IMPACT_FIRE : YR_B_IMPACT_STRIKE);
            a.index=sw;a.distance=r.bypass;
        }
        if (AppendExtraWarheads(s,*e,*out,n)==YR_B_STOP) return YR_B_STOP;
    } else {
        if (it==h.rules.end()) return YR_B_PASS;
        const auto& r=it->second;
        const bool receipt=(p.flags&YR_B_CRIT_RECEIVE)!=0;
        if (r.detonate==receipt) return YR_B_PASS;
        const bool only=!early && s.critOps && (p.flags&(YR_B_CRIT_ONLY|YR_B_CRIT_RECEIVE|YR_B_PHASED_HIT));
        const bool site=!only && e->target.kind==YR_TECHNO_BUILDING && (r.sell || r.pack);
        const bool bounce=!only && !r.bounce.name.empty() && e->actor.registration;
        auto crit=early ? h.crits.end() : h.crits.find(id);
        if (crit!=h.crits.end() && s.critOps && crit->second.detonate==bool(p.flags&YR_B_CRIT_RECEIVE)) crit=h.crits.end();
        if (!site && (only || (!r.attack && !r.track && !r.ivan)) && !bounce && crit==h.crits.end()) return YR_B_PASS;
        YR_BActorStateV1 live{};
        YR_BTargetFactsV1 facts{};
        const bool qualified=(p.flags&YR_B_CRIT_PREQUALIFIED)!=0;
        if (!AcceptEffect(s,*e,id,r.filter,p.victim_owner,live,
            (site && r.pack) || bounce || crit!=h.crits.end() ? &facts : nullptr,qualified)) return YR_B_PASS;
        if (site) {
            if (r.sell) {
                auto& a=append(YR_B_ORDER_SELL);a.target=e->target;a.index=r.force;
            } else if (facts.width>0 && facts.height>0 && StraightPath::valid(facts.origin)) {
                auto& a=append(YR_B_ORDER_PACK);a.target=e->target;a.destination=facts.origin;
                if (facts.width>2 || facts.height>2) {a.destination.x+=256;a.destination.y+=256;}
            }
        }
        HitOrders::Samples rolls{crit!=h.crits.end() && crit->second.detonate && !crit->second.perTarget};
        if (early && bounce && !receipt && r.sharedCrit) {
            // BEGIN already drew this channel. Return is slot 1 even when
            // the warhead has no critical payload or its chance was zero.
            rolls.critFirst=true;
            ++rolls.count;++rolls.shared;
        }
        if (s.critOps && crit!=h.crits.end()) {
            double captured=0.;
            if (s.critOps->critical_context(0,&captured)==1 && !std::isnan(captured))
                rolls.capture(captured,crit->second.detonate && !crit->second.perTarget);
        }
        if (!only && r.track) append(YR_B_FORCE_TRACK);
        if (bounce) {
            const auto result=ReturnPayload(s,*e,r.bounce,id,facts,h.actions[n],rolls);
            if (result==ReturnResult::Ready) ++n;
        }
        if (!only && r.attack && !live.launcher.base.driver_killed && e->actor.registration &&
            e->actor.id!=e->target.id && e->owner.generation) {
            auto& a=append(YR_B_ORDER_ATTACK);
            a.source=e->actor;a.target=e->target;a.owner=e->owner;
        }
        if (!only && r.ivan) append(YR_B_IVAN_TIMER);
        if (crit!=h.crits.end()) {
            CriticalHit::append(s,*e,id,crit->second,live,facts,rolls,n);
        }
        if (rolls.count) {
            if (e->current!=YR_B_ROLLS_READY) {
                out->value=YR_B_REQUEST_ROLLS;out->actions=nullptr;
                out->count=rolls.count;out->dx=(1u<<rolls.shared)-1;
                return YR_B_STOP;
            }
            if (p.count!=rolls.count) return YR_B_PASS;
        }
    }
    if (!n) return YR_B_PASS;
    out->actions=h.actions.data();out->count=n;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
