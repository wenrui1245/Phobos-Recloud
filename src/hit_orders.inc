// SPDX-License-Identifier: GPL-3.0-or-later
#include "return_warhead.inc"
#include "kill_weapon.inc"
void BindHitOrders(State& s,const Rules& c,int index) {
    auto& h=s.hitOrders;
    if (!h.handler) return;
    Revenge::Suppress(s,c,index);
    HitOrders::Rule r;
    if (ImpactOverride(c,"LaunchSW",r.launch,[&](auto& ids,std::string_view v,unsigned i) {
        const auto it=h.supers.find(Fold(v));
        if (i>=YR_B_MAX_ACTIONS || it==h.supers.end() || it->second<0) return false;
        ids.push_back(it->second);return true;
    })!=Result::Applied) r.launch.clear();
    if (!r.launch.empty()) {
        r.real=c.flag("LaunchSW.RealLaunch",1)!=0;
        r.bypass=(c.flag("LaunchSW.IgnoreInhibitors",0) ? YR_B_IGNORE_INHIBITORS : 0) |
            (c.flag("LaunchSW.IgnoreDesignators",1) ? YR_B_IGNORE_DESIGNATORS : 0);
    }
    r.sell=c.flag("BuildingSell",0)!=0;
    r.force=r.sell && c.flag("BuildingSell.IgnoreUnsellable",0);
    r.pack=!r.sell && c.flag("BuildingUndeploy",0) && !c.flag("BuildingUndeploy.Leave",0);
    r.attack=c.flag("Taunt",0)!=0;
    CriticalHit::bind(h,c,index);
    if (r.sell || r.pack || r.attack || h.crits.count(index)) {
        if (!ReadAffect(c,r.filter)) {r.sell=r.pack=r.attack=false;h.crits.erase(index);}
        else if (!c.flag("ApplyPerTargetEffectsOnDetonate",Rules{c.ini,"CombatDamage"}.flag("ApplyPerTargetEffectsOnDetonate",1)))
            r.sell=r.pack=r.attack=false;
    }
    BindReturnWarhead(c,r);
    BindKillWeapons(h,c,index);
    if (h.criticalRules) {
        const auto crit=h.crits.find(index);
        h.criticalRules(h.handler,index,crit==h.crits.end() ? 0u : (crit->second.detonate ? 1u : 2u)|(crit->second.power && crit->second.detonate ? 4u : 0u));
    }
    if (r.sell || r.pack || r.attack || !r.launch.empty() || h.crits.count(index) || !r.bounce.name.empty()) h.rules.emplace(index,std::move(r));
}
int32_t __cdecl HitOrderDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_TRIGGER_PLAN) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (e->kind==YR_B_AFTER_SHOT) return Shots::After(s,*e,*out);
    if (e->kind==YR_B_AFTER_SUPER) return AfterSuper(s,*e,*out);
    if (e->kind!=YR_B_BEFORE_HIT && e->kind!=YR_B_AFTER_IMPACT && e->kind!=YR_B_AFTER_KILL) return YR_B_PASS;
    auto& h=s.hitOrders;
    const auto& p=e->data.trigger_plan;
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
        out->actions=h.actions;out->count=count;return YR_B_SET;
    }
    if (!s.strikeReady || p.warhead<0 || !s.ops || !s.ops->asset ||
        (h.rules.empty() && (e->kind!=YR_B_AFTER_IMPACT || h.extras.empty()))) return YR_B_PASS;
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
        if (crit==h.crits.end()) return YR_B_PASS;
        HitOrders::Samples rolls{!crit->second.perTarget};
        CriticalHit::begin(s,*e,id,crit->second,rolls,n);
        if (n && !(p.flags&YR_B_CRIT_ONLY) && it!=h.rules.end() && !it->second.bounce.name.empty() && it->second.bounce.shared)
            rolls.hit(*e,false,true,it->second.bounce.chance);
        if (rolls.count && e->current!=YR_B_ROLLS_READY) {
            out->value=YR_B_REQUEST_ROLLS;out->count=rolls.count;out->dx=(1u<<rolls.shared)-1;return YR_B_STOP;
        }
        if (!n) return YR_B_PASS;
        out->actions=h.actions;out->count=n;return YR_B_SET;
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
        const bool only=s.critOps && (p.flags&(YR_B_CRIT_ONLY|YR_B_CRIT_RECEIVE));
        const bool site=!only && e->target.kind==YR_TECHNO_BUILDING && (r.sell || r.pack);
        const bool bounce=!only && !r.bounce.name.empty() && e->actor.registration;
        auto crit=h.crits.find(id);
        if (crit!=h.crits.end() && s.critOps && crit->second.detonate==bool(p.flags&YR_B_CRIT_RECEIVE)) crit=h.crits.end();
        if (!site && (only || !r.attack) && !bounce && crit==h.crits.end()) return YR_B_PASS;
        YR_BActorStateV1 live{};
        YR_BTargetFactsV1 facts{};
        if (!AcceptEffect(s,*e,id,r.filter,p.victim_owner,live,(site && r.pack) || bounce || crit!=h.crits.end() ? &facts : nullptr)) return YR_B_PASS;
        if (site) {
            if (r.sell) {
                auto& a=append(YR_B_ORDER_SELL);a.target=e->target;a.index=r.force;
            } else if (facts.width>0 && facts.height>0 && StraightPath::valid(facts.origin)) {
                auto& a=append(YR_B_ORDER_PACK);a.target=e->target;a.destination=facts.origin;
                if (facts.width>2 || facts.height>2) {a.destination.x+=256;a.destination.y+=256;}
            }
        }
        HitOrders::Samples rolls{crit!=h.crits.end() && crit->second.detonate && !crit->second.perTarget};
        if (s.critOps && crit!=h.crits.end()) {
            double captured=0.;
            if (s.critOps->critical_context(0,&captured)==1 && !std::isnan(captured))
                rolls.capture(captured,crit->second.detonate && !crit->second.perTarget);
        }
        if (bounce) {
            const auto result=ReturnPayload(s,*e,r.bounce,id,facts,h.actions[n],rolls);
            if (result==ReturnResult::Ready) ++n;
        }
        if (!only && r.attack && !live.launcher.base.driver_killed && e->actor.registration &&
            e->actor.id!=e->target.id && e->owner.generation) {
            auto& a=append(YR_B_ORDER_ATTACK);
            a.source=e->actor;a.target=e->target;a.owner=e->owner;
        }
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
    out->actions=h.actions;out->count=n;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
