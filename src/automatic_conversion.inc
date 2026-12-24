// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Body.Update.cpp:56 and House/Hooks.cpp:321. The host
// re-resolves type/owner after the first change, before the health test.
int32_t __cdecl AutoChangeQuery(void* user,const YR_TransitionInputV1* in) noexcept {
    if (!user || !in || in->struct_size<sizeof(*in) || !in->actor.registration ||
        !in->actor.generation || unsigned(in->actor.kind)>YR_TECHNO_BUILDING ||
        in->actor.id<=0 || in->type<0 || in->owner<0 || in->strength<=0) return -1;
    const auto& s=*static_cast<const State*>(user);
    const auto plan=s.autoChange.find(uint64_t(in->type)*4+in->actor.kind);
    if (plan==s.autoChange.end()) return -1;
    const auto& p=plan->second;
    if (in->reason==YR_TRANSITION_CAPTURE) {
        if (in->previous_owner<0 || in->previous_owner==in->owner || in->human==in->previous_human ||
            (in->human|in->previous_human)>1) return -1;
        return in->previous_human ? p.fromHuman:p.toHuman;
    }
    if (in->previous_owner!=-1) return -1;
    if (in->reason==YR_TRANSITION_AMMO && in->max_ammo>0 &&
        (p.low<0 || in->ammo>=p.low) && (p.high<0 || in->ammo<=p.high)) return p.ammo;
    if (in->reason==YR_TRANSITION_HEALTH && in->max_strength>0) {
        const auto hp=double(in->strength)/in->max_strength;
        if (hp>p.above && hp<=p.below) return p.health;
    }
    return -1;
}
bool IndexBuildings(State& s) {
    if (!s.buildingsReady) {
        if (!s.api->catalog) return false;
        const int count=s.api->catalog(YR_TYPE_BUILDING,-1,nullptr,0);
        if (count<0) return false;
        // Mobile and building catalogs are disjoint. Only index the
        // building list once, when a configured rule needs it.
        decltype(s.buildings) types;
        for (int i=0;i<count;++i) {
            char id[128]{};
            if (s.api->catalog(YR_TYPE_BUILDING,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
            auto [it,added]=types.try_emplace(Fold(id),i);
            if (!added) it->second=-1;
        }
        s.buildings.swap(types);s.buildingsReady=true;
    }
    return true;
}
int BuildingTypeIndex(State& s,std::string_view name,int index) {
    if (!IndexBuildings(s)) return -1;
    const auto it=s.buildings.find(Fold(name));
    return it!=s.buildings.end() && it->second!=index ? it->second:-1;
}
int AutoTargetType(State& s,const Rules& c,const char* field,int kind,int index) {
    char name[128]{};
    if (c.text(field,name)!=Result::Applied) return -1;
    if (kind==YR_TECHNO_BUILDING) return BuildingTypeIndex(s,name,index);
    if (!IndexTypes(s)) return -1;
    const auto it=s.byName.find(Fold(name));
    return it!=s.byName.end() && it->second>=0 && it->second%4==kind &&
        it->second/4!=index ? it->second/4:-1;
}
void BindAutoChange(State& s,const Rules& c,int kind,int index) {
    const auto key=uint64_t(index)*4+kind;
    AutoChange p;
    uint32_t mask=0;
    p.ammo=AutoTargetType(s,c,"Ammo.AutoConvertType",kind,index);
    if (p.ammo>=0) {
        p.low=c.number("Ammo.AutoConvertMinimumAmount",-1,-1,INT_MAX);
        p.high=c.number("Ammo.AutoConvertMaximumAmount",-1,-1,INT_MAX);
        // A reversed inclusive range can never match. Do not register a
        // per-tick check or claim the ammo-first order for a dead branch.
        if ((p.low>=0 || p.high>=0) && (p.high<0 || p.low<=p.high))
            mask|=YR_TRANSITION_AMMO;
        else p.ammo=-1;
    }
    p.health=AutoTargetType(s,c,"Convert.Health",kind,index);
    if (p.health>=0) {
        p.above=c.real("Convert.Health.AbovePercent",-1.,-1.,DBL_MAX);
        p.below=c.real("Convert.Health.BelowPercent",-1.,-1.,DBL_MAX);
        // Mix tests strictly above the lower bound and at or below
        // the upper bound. An omitted upper bound remains -1.
        if (p.below>0 && p.above<p.below) mask|=YR_TRANSITION_HEALTH;
        else p.health=-1;
    }
    if (kind!=YR_TECHNO_BUILDING) {
        p.fromHuman=AutoTargetType(s,c,"Convert.HumanToComputer",kind,index);
        p.toHuman=AutoTargetType(s,c,"Convert.ComputerToHuman",kind,index);
        if (p.fromHuman>=0 || p.toHuman>=0) mask|=YR_TRANSITION_CAPTURE;
    }
    if (!mask) {s.autoChange.erase(key);return;}
    s.autoChange.insert_or_assign(key,p);
    if (s.api->transitions(mask,AutoChangeQuery,&s)!=1) s.autoChange.erase(key);
}
