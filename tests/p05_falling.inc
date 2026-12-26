// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto oldActor=ops.actor;
    static int drifting=0;
    static int stale=0;
    static int reads=0;
    ops.actor=[](const YR_TechnoRefV1* ref,int slot,YR_BActorV1* a)->int32_t {
        ++reads;
        if(!ref || slot!=-1 || !a || a->struct_size<sizeof(*a) || ref->id==stale) return 0;
        a->strength=80;a->falling=ref->id!=40;a->struct_size=sizeof(*a);
        a->position={ref->id==41 ? drifting : 0,ref->id==41 ? 1 : 0,5000};
        return 1;
    };
    YR_BEventV1 edge{sizeof(edge),YR_B_DESCENT},scan{sizeof(scan),YR_B_FALL_TARGETS};
    scan.actor={19,170,40,YR_TECHNO_BUILDING};scan.owner={2,41,19};edge.owner=scan.owner;
    edge.type_index=1;
    scan.data.descent.limit=32;scan.data.descent.range=256;
    auto change=[&](int id,bool entering,uint64_t reg=0) {
        edge.actor={edge.owner.generation,reg ? reg : uint64_t(id)+100,id,YR_TECHNO_INFANTRY};
        edge.kind=entering;
        Verify(p05Edge && p05Edge(module.user,&edge,nullptr)==YR_B_PASS,"D263 edge");
    };
    YR_BReplyV1 r{};
    auto count=[&] {
        r={sizeof(r)};
        const int rc=p05Query ? p05Query(module.user,&scan,&r) : -1;
        Verify((rc==YR_B_PASS && !r.selection && !r.count) ||
            (rc==YR_B_SET && r.value==1 && r.selection && r.count),"D263 full response");
        return r.count;
    };
    Verify(count()==0 && !reads,"D263 empty path");
    change(43,true);change(41,true);change(42,true);
    const auto digest=word(module.user);
    change(41,true);change(41,false,777);
    Verify(digest && word(module.user)==digest && count()==3 && r.selection[0].id==43 &&
        r.selection[1].id==41 && r.selection[2].id==42,"D263 ordered duplicate and stale exit");
    drifting=256;Verify(count()==3,"D263 integer distance inclusive");
    drifting=257;Verify(count()==2 && r.selection[1].id==42,"D263 live drift");
    scan.data.descent.range=0;Verify(count()==3,"D263 native weapon range");
    stale=43;Verify(count()==2 && r.selection[0].id==41,"D263 invalid live ref");
    stale=0;drifting=0;
    scan.data.descent.limit=2;Verify(!count(),"D263 do not truncate");
    scan.data.descent.limit=32;
    std::vector<uint8_t> save(module.state_size);
    constexpr uint32_t offset=Save24::Descent.begin;
    Verify(module.save(module.user,save.data(),module.state_size) &&
        module.validate(module.user,save.data(),module.state_size) &&
        !module.validate(module.user,save.data(),offset),"D263 round trip and old size");
    withFalling=save;
    const auto bindDrop=[](YR_SavedActorV1 ref,YR_TechnoRefV1* live)->int32_t {
        *live={20,900u+uint64_t(ref.id),ref.id,ref.kind};return 1;
    };
    auto bad=save;
    std::memcpy(bad.data()+offset+16,bad.data()+offset+8,8);
    Verify(!module.validate(module.user,bad.data(),module.state_size) && word(module.user)==digest,
        "D263 reject duplicate without mutation");
    bad=save;bad[offset+32776-1]=1;
    Verify(!module.validate(module.user,bad.data(),module.state_size),"D263 reject nonzero padding");
    bad=save;bad[offset]^=1;
    Verify(!module.validate(module.user,bad.data(),module.state_size),"D263 wrong format");
    change(41,false);Verify(count()==2,"D263 landing");
    change(41,true);Verify(count()==3 && r.selection[2].id==41 && word(module.user)!=digest,
        "D263 reentry order changes digest");
    onRetire(module.user,43);Verify(count()==2 && r.selection[0].id==42,"D263 death");
    module.clear(module.user);
    Verify(!word(module.user) && !count(),"D263 cross session");
    Verify(!module.restore(module.user,save.data(),module.state_size,
        [](YR_SavedActorV1 ref,YR_TechnoRefV1* live)->int32_t {
            *live={20,900u+uint64_t(ref.id),ref.id,ref.kind};return ref.id==41 ? 0 : 1;
        }) && !word(module.user) && !count(),"D263 failed rebind clears prefix");
    Verify(!module.restore(module.user,save.data(),module.state_size,
        [](YR_SavedActorV1 ref,YR_TechnoRefV1* live)->int32_t {
            *live={20,910,ref.id,ref.kind};return 1;
        }) && !word(module.user) && !count(),"D263 duplicate restored registration");
    Verify(module.restore(module.user,save.data(),module.state_size,bindDrop) &&
        word(module.user)==digest && !count(),"D263 restore opaque generation");
    scan.actor.generation=scan.owner.generation=edge.owner.generation=20;
    Verify(count()==3 && r.selection[0].registration==943 && r.selection[1].id==41,
        "D263 rebind order");
    change(41,false,941);change(42,false,942);onRetire(module.user,43);
    Verify(!word(module.user) && !count(),"D263 unlink all");
    ops.actor=oldActor;
}
