// SPDX-License-Identifier: GPL-3.0-or-later
int MarkerMask(const Rules& c,const char* key,int fallback) {
    YRpp::Ini::Read<256>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view v) {
            const int parsed=Conversion::house(v);
            if (parsed<0) return false;
            fallback=parsed;return true;
        });
    return fallback;
}
void BindExtras(WeaponExtras& x,const Rules& c,const Rules& g,const Rules& damage,int kind,int index) {
    if (!x.ready) {
        x.visibility=MarkerMask({c.ini,"AudioVisual"},"IvanIconVisibility",YR_B_MARK_SELF);
        x.centered=damage.flag("IvanBombAttachToCenter",0)!=0;
        x.ignore=g.flag("AmbientDamage.IgnoreTarget",0)!=0;
        x.suppress=(!g.flag("Explodes.KillPassengers",1) ? 1u : 0u) |
            (!g.flag("Explodes.DuringBuildup",1) ? 2u : 0u) |
            (!damage.flag("FireDeathWeaponOnCrushed",0) ? 4u : 0u);
        x.globalDeathDamage=damage.flag("UseGlobalDeathWeaponDamage",0)!=0;
        x.ready=true;
    }
    if (!x.death) return;
    unsigned mask=x.suppress;
    if (c.flag("FireDeathWeaponOnCrushed",!(mask&4))) mask&=~4u; else mask|=4;
    if (c.flag("Explodes.KillPassengers",!(mask&1))) mask&=~1u; else mask|=1;
    if (kind==YR_TECHNO_BUILDING) {
        if (c.flag("Explodes.DuringBuildup",!(mask&2))) mask&=~2u; else mask|=2;
    }
    const auto k=uint64_t(index)*4+kind;
    if (mask==x.suppress) x.exceptions.erase(k);else x.exceptions.insert_or_assign(k,mask);
}
void BindExtraWeapon(WeaponExtras& x,const Rules& w,int index) {
    if (!x.ready || (!x.marker && !x.ambient)) return;
    char ambient[128]{};
    if (w.text("AmbientDamage.Warhead",ambient)==Result::Applied && *ambient) x.ambientWarheads.insert_or_assign(index,ambient);
    else x.ambientWarheads.erase(index);
    const int mask=MarkerMask(w,"IvanBomb.Visibility",x.visibility);
    const bool ignore=w.flag("AmbientDamage.IgnoreTarget",x.ignore)!=0;
    if (mask!=x.visibility || ignore!=x.ignore) x.weapons.insert_or_assign(index,WeaponExtras::Weapon{mask,ignore});
    else x.weapons.erase(index);
}
int32_t __cdecl ExtraDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& x=s.extras;
    if (!x.ready) return YR_B_PASS;
    if (e->stage==YR_B_DEATH_GATE) {
        if (!e->actor.registration || e->actor.kind>YR_TECHNO_BUILDING || e->type_index<0) return YR_B_PASS;
        if (e->kind==YR_B_DEATH_GLOBAL_DAMAGE) {
            if (!x.globalDeathDamage) return YR_B_PASS;
            out->value=1;return YR_B_SET;
        }
        const auto it=x.exceptions.find(uint64_t(e->type_index)*4+e->actor.kind);
        const auto flags=it==x.exceptions.end() ? x.suppress : it->second;
        if (e->kind==YR_B_DEATH_CRUSHED) {
            if (!x.death || (flags&4) || e->original || e->current || e->actor.id<=0 ||
                !e->actor.generation || e->actor.generation!=e->owner.generation ||
                unsigned(e->actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
            // UnitClass settles exactly once, with the native or replaced loadout.
            out->value=1;return YR_B_SET;
        }
        const auto& d=e->data.death;
        // mission.cpp Missions: Construction=18, Selling=19. The queued
        // mission alone is not an active buildup.
        if ((e->kind==YR_B_DEATH_CARGO && (flags&1)) ||
            (e->kind==YR_B_DEATH_EXPLODES && d.building && (flags&2) && (d.mission==18 || d.mission==19))) {
            out->value=0;return YR_B_SET;
        }
        return YR_B_PASS;
    }
    const bool local=e->stage==YR_B_BOMB_MARKER;
    if ((local || e->stage==YR_B_BOMB_CENTER) && e->kind==1) {
        if (!x.centered || e->instance<0) return YR_B_PASS;
        out->value=1;return YR_B_SET;
    }
    if (!s.runs.ready || (local ? (e->kind!=0 || e->instance<0) : e->stage!=YR_B_AMBIENT)) return YR_B_PASS;
    const int weapon=local ? e->type_index : e->data.combat.weapon;
    auto mask=x.visibility;
    auto ignore=x.ignore;
    if (weapon>=0 && !x.weapons.empty()) {
        if (!s.ops || !s.ops->asset) return YR_B_PASS;
        const int index=CombatOrdinal(s,*e,YR_TYPE_WEAPON,weapon);
        if (index<0) return YR_B_PASS;
        if (const auto it=x.weapons.find(index);it!=x.weapons.end()) {
            mask=it->second.visibility;ignore=it->second.ignore;
        }
    }
    if (local) out->value=mask;
    else if (ignore && weapon>=0 && e->actor.registration) out->value=0;
    else return YR_B_PASS;
    return YR_B_SET;
}
