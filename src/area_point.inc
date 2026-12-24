// SPDX-License-Identifier: GPL-3.0-or-later
namespace WeaponFilter {
// Mix Hooks.Firing passes no owning house for self; only cell and
// occupant categories apply to that cell. A failed read is not an empty tile.
int SelfCell(const State& s,const YR_BEventV1& e,YR_BPointV1 origin,int mask) {
    if(mask==63) return 1;
    if(!mask) return 0;
    // Kind 1 position is the requested target in cells, not the firer's
    // tile. target_facts(self) already resolved its origin in world leptons.
    const auto* ops=s.ops;
    const bool bridge=(e.data.scene.flags&1)!=0;
    const auto generation=e.actor.generation;
    if(bridge || (mask&(Land|Water))==Land || (mask&(Land|Water))==Water) {
        YR_BSurfaceV1 tile{sizeof(tile)};
        if(!ops->surface || ops->surface(generation,origin,&tile)!=1 ||
            tile.struct_size<sizeof(tile) || unsigned(tile.water)>1 ||
            unsigned(tile.bridge)>1 || (bridge && !tile.bridge)) return -1;
        if((mask&(Land|Water)) && !(mask&((tile.water && !bridge) ? Water : Land))) return 0;
    }
    constexpr int actors=Infantry|Unit|Building;
    if(!(mask&Contents) || (mask&actors)==actors) return 1;
    if(ops->struct_size<offsetof(YR_BOperationsV1,members)+sizeof(ops->members) ||
        !ops->members) return -1;
    // One occupancy chain, once per filtered self shot. An incomplete
    // prefix cannot establish that every member of this layer qualifies.
    YR_BMemberV1 rows[YR_CELL_LIMIT]{};
    const int n=ops->members(generation,origin,bridge,rows,YR_CELL_LIMIT,sizeof(*rows));
    if(unsigned(n)>YR_CELL_LIMIT) return -1;
    for(int i=0;i<n;++i) {
        const auto& ref=rows[i].ref;
        if(!ref.registration || ref.id<=0 || ref.generation!=generation ||
            unsigned(ref.kind)>YR_TECHNO_BUILDING) return -1;
        // Members has no IsStrange fact. Never infer it from dimensions.
        if(ref.kind==YR_TECHNO_BUILDING && bool(mask&Building)!=bool(mask&Unit)) return -1;
        if(!(mask&(ref.kind==YR_TECHNO_INFANTRY ? Infantry : Unit))) return 0;
    }
    return 1;
}

int32_t __cdecl AreaPoint(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if(!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_AREA_POINT || e->kind!=1 || e->original!=-1 || e->current!=-1 ||
        e->actor.id<=0 || !e->actor.generation || !e->actor.registration ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING || e->instance!=e->actor.id ||
        e->actor.generation!=e->owner.generation || e->owner.slot<0 || e->owner.id<=0 ||
        e->type_index<0 || e->data.scene.facing<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& p=s.weaponFilter;
    if(!p.area || !p.checkSelf || !s.runs.ready || !s.ops ||
        s.ops->struct_size<offsetof(YR_BOperationsV1,target_facts)+sizeof(s.ops->target_facts) ||
        !s.ops->target_facts || !s.ops->actor) return YR_B_PASS;
    const int weapon=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->type_index);
    if(weapon<0) return YR_B_PASS;
    const auto it=p.rules.find(weapon);
    if(it==p.rules.end() || !it->second.self) return YR_B_PASS;
    YR_BActorV1 a{sizeof(a)};
    if(s.ops->actor(&e->actor,e->data.scene.facing,&a)!=1 || a.struct_size<sizeof(a) ||
        a.strength<=0 || a.weapon!=e->type_index || a.warhead<0) return YR_B_PASS;
    const int wh=CombatOrdinal(s,*e,YR_TYPE_WARHEAD,a.warhead);
    if(wh<0) return YR_B_PASS;
    YR_BTargetDetailsV1 facts{};
    facts.base.struct_size=sizeof(facts);
    if(s.ops->target_facts(e->owner,&e->actor,&e->actor,weapon,wh,&facts.base)!=1 ||
        facts.base.struct_size<sizeof(facts) || facts.verses_nonzero>1) return YR_B_PASS;
    const int valid=facts.verses_nonzero ? SelfCell(s,*e,facts.base.origin,it->second.targets) : 0;
    if(valid<0) return YR_B_PASS;
    out->value=valid;return YR_B_SET;
}
}
