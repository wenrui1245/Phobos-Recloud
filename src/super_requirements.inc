// SPDX-License-Identifier: GPL-3.0-or-later
// Included in SuperPlans. Mix SWHelpers::IsAvailable. Ares, country,
// single-building, shot and control checks remain host conditions.
void bindRequirements(State& s,const Rules& c,int slot) {
    SuperPrograms::Requirement r;
    r.level=c.number("SW.TechLevel",0,INT_MIN,INT_MAX);
    const auto resolve=[&](const char* key,std::vector<int>& dest) {
        return list(c,key,[&](auto id,unsigned) {
            if (!s.supers.dependency || !IndexTypes(s) || !IndexBuildings(s)) return false;
            const auto name=Fold(id);
            auto mobile=s.byName.find(name);
            auto building=s.buildings.find(name);
            if (mobile!=s.byName.end()) {
                if (mobile->second<0 || building!=s.buildings.end()) return false;
                dest.push_back(mobile->second);
            } else {
                if (building==s.buildings.end() || unsigned(building->second)>INT_MAX/4) return false;
                dest.push_back(4*building->second+YR_TECHNO_BUILDING);
            }
            return true;
        },2048)!=Result::Invalid;
    };
    if (!resolve("SW.AuxTechnos",r.any) || !resolve("SW.NegTechnos",r.none)) return;
    if (!r.level && r.any.empty() && r.none.empty()) return;
    for (int id:r.any) s.supers.watched.insert(id);
    for (int id:r.none) s.supers.watched.insert(id);
    s.supers.requirements.emplace(slot,std::move(r));
}

int32_t __cdecl availability(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !e->owner.generation || e->owner.id<0 || e->type_index<0) return YR_B_PASS;
    const auto& state=*static_cast<const State*>(user);
    const auto& p=state.supers;
    if (!state.strikeReady || !p.eligible || !p.counts || !p.counts->prerequisite) return YR_B_PASS;
    if (e->stage==YR_B_SUPER_DEPENDENCY && p.dependency) {
        if (unsigned(e->kind)>YR_TECHNO_BUILDING || e->type_index>INT_MAX/4 ||
            (e->data.dependency.delta!=1 && e->data.dependency.delta!=-1) ||
            !p.watched.contains(e->type_index*4+e->kind)) return YR_B_PASS;
        out->value=1;
        return YR_B_SET;
    }
    if (e->stage!=YR_B_SW_ELIGIBLE || !e->current) return YR_B_PASS;
    auto it=p.requirements.find(e->type_index);
    if (it==p.requirements.end()) return YR_B_PASS;
    const auto& r=it->second;
    const auto any=[&](const auto& ids) {
        // Only specifically named prerequisites, in source order. Live counts
        // avoid duplicating capture, upgrade and virtual-building lifetimes.
        for (int key:ids) {
            YR_BPrerequisiteV1 facts{sizeof(facts)};
            if (p.counts->prerequisite(e->owner,key%4,key/4,&facts)!=1 ||
                facts.struct_size<sizeof(facts) || facts.owned<0 || facts.virtual_count<0 ||
                unsigned(facts.building_requirement)>1) return -1;
            if (key%4==YR_TECHNO_BUILDING ? facts.building_requirement || facts.virtual_count :
                facts.owned>0) return 1;
        }
        return 0;
    };
    if (e->data.eligibility.tech_level>=r.level) {
        const int found=r.any.empty() ? 1:any(r.any);
        if (found<0 || (found && any(r.none)!=1)) return YR_B_PASS;
    }
    out->value=0; // Veto only. Never turn an earlier refusal into a grant.
    return YR_B_SET;
}
