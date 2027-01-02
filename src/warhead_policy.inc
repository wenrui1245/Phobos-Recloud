// SPDX-License-Identifier: GPL-3.0-or-later
int WarheadOrdinal(const State& s,const YR_BEventV1& e,const char* name) {
    if (e.type_index<0) return -1;
    if (e.target.generation && s.ops && s.ops->asset)
        return s.ops->asset(e.target.generation,YR_TYPE_WARHEAD,nullptr,e.type_index);
    if (e.owner.generation || e.actor.generation) return CombatOrdinal(s,e,YR_TYPE_WARHEAD,e.type_index);
    if (!name || !*name) return -1;
    const auto it=s.warheadIndex.find(name);
    return it==s.warheadIndex.end() ? -1 : it->second;
}
int32_t __cdecl WarheadDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& p=s.warheads;
    if (!s.strikeReady) return YR_B_PASS;
    if (e->stage==YR_B_SIGNED_ARMOR) {
        const auto& h=e->data.signed_damage;
        if (h.amount>=0 || h.warhead<0) return YR_B_PASS;
        bool enabled=p.negative;
        if (!p.signedExceptions.empty()) {
            const int id=CombatOrdinal(s,*e,YR_TYPE_WARHEAD,h.warhead);
            if (id<0) return YR_B_PASS;
            if (auto it=p.signedExceptions.find(id);it!=p.signedExceptions.end()) enabled=it->second;
        }
        if (!enabled) return YR_B_PASS;
        out->value=1;return YR_B_SET;
    }
    if (p.rules.empty() || (e->stage!=YR_B_ROCK && e->stage!=YR_B_TEMPORAL_STEP)) return YR_B_PASS;
    const auto it=p.rules.find(WarheadOrdinal(s,*e,e->stage==YR_B_ROCK ? e->data.scene.type_name : e->data.hit_policy.warhead));
    if (it==p.rules.end()) return YR_B_PASS;
    const auto& r=it->second;
    if (e->stage==YR_B_TEMPORAL_STEP) {
        if (!r.temporal || !e->actor.registration || !e->target.registration) return YR_B_PASS;
        out->value=r.temporal;return YR_B_SET;
    }
    if (r.amplitude==INT_MIN && r.rock==1.) return YR_B_PASS;
    const double amplitude=(r.amplitude==INT_MIN ? e->original : r.amplitude)*(.01*r.rock);
    if (!(amplitude>=0. && amplitude<=double(INT_MAX)*1.e6)) return YR_B_PASS;
        out->vz=YR_B_WIDE;
    out->value=1;out->vx=amplitude;return YR_B_STOP;
} catch (...) {return YR_B_PASS;}

int32_t __cdecl FrenzyHit(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_HIT_POLICY || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& p=s.warheads;
    if (!s.strikeReady || !s.frenzyHit || (p.rules.empty() && s.psychedelic.empty() &&
        (e->kind!=YR_B_POLICY_EFFECTS || s.mapEffects.rules.empty()))) return YR_B_PASS;
    const auto& h=e->data.hit_policy;
    // A projectile denial aborts the whole detonation, including eligible neighbors.
    // Filter one recipient at a time before area effects and on damage receipt.
    const bool recipient=e->kind==YR_B_POLICY_AREA || e->kind==YR_B_POLICY_RECEIVE;
    if (recipient && !ValidHitTarget(*e)) return YR_B_PASS;
    const int id=WarheadOrdinal(s,*e,h.warhead);
    if (id<0) return YR_B_PASS;
    const auto it=p.rules.find(id);
    const auto* r=it==p.rules.end() ? nullptr : &it->second;
    if (e->kind==YR_B_POLICY_EFFECTS) {
        if (!ValidHitTarget(*e)) return YR_B_PASS;
        // This predicate is queried once on the original recipient before
        // any conversion, shatter or attachment. Never apply a multiplier.
        if (r && r->denies(*e)) {
            out->value=YR_B_POLICY_DENY;return YR_B_SET;
        }
        if (unsigned(e->instance)<=1 && !s.mapEffects.rules.empty()) {
            const auto entry=s.mapEffects.rules.find(id);
            const int skip=e->instance ? YR_B_BLAST_SKIP_AIR : YR_B_BLAST_SKIP_GROUND;
            if (entry!=s.mapEffects.rules.end() && (entry->second.shape&skip)) {
                out->value=YR_B_POLICY_DENY;return YR_B_SET;
            }
        }
        return YR_B_PASS;
    }
    if (e->kind==YR_B_POLICY_SHRAPNEL) {
        if (!r || !s.ops || !s.ops->asset || !ValidHitTarget(*e) || h.projectile<0 ||
            !r->denies(*e)) return YR_B_PASS;
        // No projectile profile means Mix's default: obey the parent warhead.
        const auto& profiles=s.projectiles.profiles;
        const auto profile=profiles.find(s.ops->asset(e->target.generation,YR_TYPE_BULLET,nullptr,h.projectile));
        if (profile!=profiles.end() && !profile->second.obeyShrapnel) return YR_B_PASS;
        out->value=YR_B_POLICY_DENY;return YR_B_SET;
    }
    if (e->kind==YR_B_POLICY_FOOTPRINT && r && r->merge) {
        out->value=YR_B_POLICY_MERGE;return YR_B_SET;
    }
    if (e->kind==YR_B_POLICY_DIRECT && r && r->snap>=0 && h.amount) {
        out->value=YR_B_POLICY_SINGLE;out->dx=r->snap;return YR_B_SET;
    }
    if (recipient && r && r->denies(*e)) {out->value=YR_B_POLICY_DENY;return YR_B_SET;}
    if (e->kind!=YR_B_POLICY_RECEIVE) return YR_B_PASS;
    // Compose the existing allied exception with the multiplier. Two
    // subscriptions would lose one of these on the first accepted answer.
    int flags=(h.relation==1 || h.relation==2) && s.psychedelic.contains(id) ? YR_B_POLICY_ALLIED : 0;
    if (r && r->scale && h.amount) {
        if (e->original==YR_B_POLICY_HEALTH && (r->source || r->target)) {
            out->value=flags|YR_B_POLICY_HEALTH|YR_B_POLICY_SCALE|YR_B_POLICY_KEEP_ONE|YR_B_POLICY_KEEP_ZERO;
            out->vx=r->houseMultiplier(*e);
            out->vy=r->source;
            out->vz=r->target;
            return YR_B_SET;
        }
        const double m=r->multiplier(*e);
        if (m>=0. && m!=1. && std::isfinite(m)) {
            flags|=YR_B_POLICY_SCALE|YR_B_POLICY_KEEP_ONE;out->vx=m;
            if (m==0.) flags|=YR_B_POLICY_KEEP_ZERO;
        }
    }
    if (!flags) return YR_B_PASS;
    out->value=flags;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
