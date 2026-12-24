// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto oldActor=ops.actor;
    const auto oldFacts=ops.target_facts;
    const auto oldSurface=ops.surface;
    const auto oldMembers=ops.members;
    static bool shortFacts=false,deck=false,other=false,stale=false,shortSurface=false;
    static unsigned versus=1;
    static int land=0,expectedWeapon=80,invalid=0,memberCalls=0;
    ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* a)->int32_t {
        if(slot!=1 || a->struct_size<sizeof(*a)) return 0;
        a->strength=10;a->warhead=91;a->weapon=expectedWeapon;return 1;
    };
    ops.target_facts=[](YR_BHouseV1 h,const YR_TechnoRefV1* a,const YR_TechnoRefV1* t,
        int w,int wh,YR_BTargetFactsV1* f)->int32_t {
        if(!a || !t || h.id!=41 || a->id!=74 || t->id!=74 || w!=0 || wh!=1 ||
            f->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        f->damage100=0;
        f->origin={77*256+33,88*256+233,42};
        if(shortFacts) f->struct_size=sizeof(*f);
        else reinterpret_cast<YR_BTargetDetailsV1*>(f)->verses_nonzero=versus;
        return 1;
    };
    ops.surface=[](uint64_t g,YR_BPointV1 p,YR_BSurfaceV1* result)->int32_t {
        if(g!=19 || p.x!=77*256+33 || p.y!=88*256+233 || p.z!=42 ||
            result->struct_size<sizeof(*result)) return 0;
        result->water=!!(land&YR_CELL_WATER);
        result->bridge=!!(land&YR_CELL_HAS_BRIDGE);
        if(shortSurface) --result->struct_size;
        return 1;
    };
    ops.members=[](uint64_t g,YR_BPointV1 p,int layer,YR_BMemberV1* rows,
        uint32_t capacity,uint32_t stride)->int32_t {
        ++memberCalls;
        if(g!=19 || p.x!=77*256+33 || p.y!=88*256+233 || p.z!=42 || layer!=int(deck) ||
            !rows || capacity<2 || stride!=sizeof(*rows)) return -1;
        rows[0].ref={19,100,74,YR_TECHNO_UNIT};
        if(stale) ++rows[0].ref.generation;
        rows[1].ref={19,101,75,YR_TECHNO_INFANTRY};
        if(invalid==1) return -1;
        if(invalid==2) return int(capacity+1);
        if(invalid==3) rows[0].ref.kind=YR_TECHNO_BUILDING;
        return other ? 2 : 1;
    };
    YR_BEventV1 f{sizeof(f),YR_B_AREA_POINT};
    f.actor={19,100,74,YR_TECHNO_UNIT};f.target={19,101,75,YR_TECHNO_INFANTRY};
    f.owner={2,41,19};f.kind=1;f.instance=74;f.data.scene.facing=1;
    f.original=f.current=-1;f.type_index=80;
    const auto area=[&]() {
        YR_BReplyV1 r{sizeof(r),-8};
        const int rc=p05Area ? p05Area(module.user,&f,&r) : -1;
        return rc==YR_B_SET ? r.value : rc==YR_B_PASS && r.value==-8 ? -1 : -2;
    };
    Verify(area()==1,"N169 exact nonzero despite zero damage");
    versus=0;Verify(area()==0,"N169 zero verses denies self");
    versus=1;shortFacts=true;Verify(area()==-1,"N169 short facts");shortFacts=false;
    land=YR_CELL_WATER|YR_CELL_HAS_BRIDGE;
    Verify(area()==0,"N169 below bridge water");
    Verify(memberCalls==1,"N169 surface rejection avoids occupant query");
    deck=true;f.data.scene.flags=1;
    Verify(area()==1 && memberCalls==2,"N169 coordinated self origin and deck");other=true;
    Verify(area()==0,"N169 second occupant veto");other=false;
    expectedWeapon=81;Verify(area()==-1,"N169 selected slot changed");expectedWeapon=80;
    f.type_index=81;Verify(area()==-1,"N169 base remains native");f.type_index=80;
    f.kind=3;Verify(area()==-1,"N169 unrelated candidate");f.kind=1;
    invalid=1;Verify(area()==-1,"N169 member read error");
    invalid=2;Verify(area()==-1,"N169 members truncated");
    invalid=3;Verify(area()==-1,"N169 unknown strange building");invalid=0;
    stale=true;Verify(area()==-1,"N169 stale cell occupant");stale=false;
    shortSurface=true;Verify(area()==-1,"N169 short surface");shortSurface=false;
    land=0;Verify(area()==-1,"N169 bridge no longer present");land=YR_CELL_HAS_BRIDGE;
    const auto oldSize=ops.struct_size;
    ops.struct_size=offsetof(YR_BOperationsV1,members);Verify(area()==-1,"N169 short operations");
    ops.struct_size=oldSize;
    ops.members=nullptr;Verify(area()==-1,"N169 missing members");
    ops.surface=oldSurface;ops.members=oldMembers;ops.actor=oldActor;ops.target_facts=oldFacts;
}
