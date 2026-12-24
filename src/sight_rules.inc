// SPDX-License-Identifier: GPL-3.0-or-later
// Mix BuildingType/Hooks.cpp:724,737 and Techno/Hooks.cpp:3187.
// Reuse the country catalog pass in Countries. Explicit rules only:
// absent overrides preserve the host's alliance, spy and sight modifiers.
void BindSight(State& s,const Rules& c,int kind,int index) {
    auto& v=s.sight;
    if (s.revealRadius && kind==YR_TECHNO_BUILDING) {
        const int radius=c.number("RevealToAll.Radius",-1,0,512);
        if (radius>=0) v.radii.insert_or_assign(index,radius);
        else v.radii.erase(index);
    }
    const auto key=uint64_t(index)*4+kind;
    unsigned mask=UINT_MAX;
    if (PhobosCargo::Houses(c,"RevealHouses",mask) && s.sightShare && mask!=UINT_MAX)
        v.types.insert_or_assign(key,mask);
    else v.types.erase(key);
}
int32_t __cdecl SightDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !e->actor.registration || !e->actor.generation || e->actor.id<=0 || e->instance!=e->actor.id ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING || e->type_index<0 ||
        e->owner.generation!=e->actor.generation || e->owner.id<=0 || e->owner.slot<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& v=s.sight;
    if (e->stage==YR_B_REVEAL_RADIUS && s.revealRadius && e->actor.kind==YR_TECHNO_BUILDING) {
        const auto it=v.radii.find(e->type_index);
        if (it==v.radii.end()) return YR_B_PASS;
        out->value=it->second;
        return YR_B_SET;
    }
    if (e->stage!=YR_B_SIGHT_SHARE || !s.sightShare || e->kind<1 || e->kind>3) return YR_B_PASS;
    const auto& a=e->data.audience;
    if (a.subject.generation!=e->owner.generation || a.subject.slot!=e->owner.slot ||
        a.subject.id!=e->owner.id || a.viewer.generation!=e->owner.generation ||
        a.viewer.slot<0 || a.viewer.id<=0 || a.relation<1 || a.relation>3 ||
        (a.relation==1)!=(a.viewer.id==a.subject.id) ||
        (a.relation==1)!=(a.viewer.slot==a.subject.slot)) return YR_B_PASS;
    unsigned mask=v.fallback;
    const auto type=v.types.find(uint64_t(e->type_index)*4+e->actor.kind);
    if (type!=v.types.end()) mask=type->second;
    else {
        if (!v.ready || !a.country || !*a.country) return YR_B_PASS;
        const auto country=v.countries.find(a.country);
        if (country!=v.countries.end()) mask=country->second;
    }
    if (mask==UINT_MAX) return YR_B_PASS;
    const bool matches=(mask&(1u<<(a.relation-1)))!=0;
    // CanTargetHouse treats Neutral as an additional match for a non-owner.
    // Only query the exact viewer slot if that fact could change the result.
    if (!matches && a.relation!=1 && (mask&8)) {
        YR_OwnerInfoV1 viewer{};
        if (!s.sightHouse || s.sightHouse(a.viewer.generation,a.viewer.slot,a.viewer.id,&viewer)!=YR_TECHNO_OK ||
            viewer.slot!=a.viewer.slot || viewer.id!=a.viewer.id) return YR_B_PASS;
        out->value=(viewer.flags&YR_OWNER_PASSIVE)!=0;
    } else out->value=matches;
    return YR_B_SET;
}
