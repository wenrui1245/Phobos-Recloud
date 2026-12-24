// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/WeaponHelpers.cpp PickWeaponIndex. This hook is for ordinary
// fallback only. Native fixed choices must have returned before it runs.
namespace Secondary {
void Bind(State::Secondary& p,const Rules& c,uint64_t id) {
    p.locked.erase(id);
    if(!c.flag("NoSecondaryWeaponFallback",0) || c.flag("Gunner",0) ||
        c.flag("IsGattling",0) || c.flag("MultiWeapon",0) || c.number("TurretCount",0,0,INT_MAX)>0) return;
    State::Secondary::Rule rule;
    rule.allowAA=c.flag("NoSecondaryWeaponFallback.AllowAA",0)!=0;
    if(c.number("Ammo",-1,INT_MIN,INT_MAX)>0) {
        const int slot=c.number("NoAmmoWeapon",-1,INT_MIN,INT_MAX);
        if(slot==-1 || slot==1)
            rule.noAmmo=c.number("NoAmmoAmount",0,INT_MIN,INT_MAX);
    }
    p.locked.emplace(id,rule);
}
int32_t __cdecl Decide(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if(!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_FALLBACK || e->type_index<0 || e->current!=1 || e->original!=1) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& p=s.secondary;
    const bool filter=e->target.registration && s.runs.ready && s.weaponFilter.checkTarget;
    if(!p.handle || (!filter && p.locked.empty()) || !e->actor.registration || !e->actor.generation ||
        e->actor.id<=0 || unsigned(e->actor.kind)>YR_TECHNO_BUILDING || e->owner.id<=0 ||
        e->owner.slot<0 || e->owner.generation!=e->actor.generation) return YR_B_PASS;
    if(e->target.registration && !WeaponFilter::Pair(*e)) return YR_B_PASS;
    const auto& v=e->data.fallback;
    if(v.primary<0 || v.secondary<0 || v.projectile<0 || unsigned(v.aa)>1 ||
        unsigned(v.airborne)>1 || unsigned(v.available)>1 || v.layer< -1) return YR_B_PASS;
    // Mix PickWeaponIndex checks the actual secondary before fallback
    // exceptions. This stage can veto it, never force it over a fixed slot.
    const auto it=p.locked.find(uint64_t(e->type_index)*4+e->actor.kind);
    int secondary=-1;
    if(filter) {
        secondary=CombatOrdinal(s,*e,YR_TYPE_WEAPON,v.secondary);
        const auto hit=s.weaponFilter.rules.find(secondary);
        if(secondary>=0 && hit!=s.weaponFilter.rules.end() && hit->second.filter &&
            WeaponFilter::Human(s,*e)>=0 && WeaponFilter::Denied(s,*e,hit->second)) {
            // A class-only veto need not have resolved this target yet.
            YR_TechnoSnapshotV1 target{};
            if(s.reader->read && s.reader->read(&e->target,YR_TECHNO_ANY_TYPE,&target)==YR_TECHNO_OK &&
                target.strength>0 && !(target.flags&YR_TECHNO_IN_LIMBO)) {
                out->value=0;
                return YR_B_SET;
            }
        }
    }
    if(it==p.locked.end()) return YR_B_PASS;
    // A fixed low-ammo slot already wins in the host. The wildcard -1
    // only lifts the veto, even when the normal shot would cost more.
    if(v.rounds>=0 && v.rounds<=it->second.noAmmo) return YR_B_PASS;
    if(e->target.registration) {
        if(v.airborne) {
            if(v.aa && it->second.allowAA) return YR_B_PASS;
        } else {
            // An anti-underground secondary remains eligible even with
            // AllowAA disabled. Only query live layer for an AU weapon.
            if(!s.runs.ready) return YR_B_PASS;
            if(!s.targeting.underground.empty()) {
                const int index=filter ? secondary : CombatOrdinal(s,*e,YR_TYPE_WEAPON,v.secondary);
                if(index<0) return YR_B_PASS;
                if(s.targeting.underground.contains(index)) {
                    YR_BActorStateV1 target{};
                    if(!WeaponFilter::Snapshot(s,e->target,target) || target.underground) return YR_B_PASS;
                }
            }
        }
    }
    out->value=0;
    return YR_B_SET;
}
}
