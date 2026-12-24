// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto oldActor=ops.actor;auto oldFacts=ops.target_facts;
    static int scans;
    scans=0;
    ops.actor=[](const YR_TechnoRefV1* t,int,YR_BActorV1* a)->int32_t {
        if (a->struct_size<sizeof(YR_BActorStateV1)) return 0;
        auto& cur=*reinterpret_cast<YR_BActorStateV1*>(a);
        cur.active=1;cur.sinking=t->id==5;a->strength=10;a->owner={2,3,19};return 1;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1* t,int,int id,YR_BTargetFactsV1* r)->int32_t {
        if (id!=3 || r->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        r->owner={2,3,19};r->allied=t->id==3;
        reinterpret_cast<YR_BTargetDetailsV1*>(r)->verses_nonzero=t->id!=4;return 1;
    };
    auto e=born;e.stage=YR_B_WORLD_HIT;e.owner={1,2,19};e.instance=23;
    auto& p=e.data.world_hit;
    p={"POWER",93,81,9,1,4,4,5,14,[](uint32_t kind,int i,YR_TechnoRefV1* t)->int32_t {
        Verify(kind==YR_TECHNO_UNIT || kind==YR_TECHNO_AIRCRAFT,"only requested categories");
        ++scans;if (i==4) return 0;
        t->generation=19;t->id=kind==YR_TECHNO_UNIT ? i+2 : 1;t->registration=t->id+10;t->kind=kind;return 1;
    }};
    YR_BReplyV1 a{};
    auto run=[&]{a={sizeof(a)};return worldBlastHooks[0](module.user,&e,&a);};
    Verify(run()==YR_B_SET && a.value==YR_B_WORLD_FULL && a.count==2 && a.selection[0].id==1 &&
        a.selection[1].id==2 && scans==6,"aircraft first, no allies, zero verses, sinking or removed");
    p.aircraft=p.units=0;
    Verify(run()==YR_B_SET && !a.count && !a.selection && scans==6,"empty replaces native");
    p.units=15;
    Verify(run()==YR_B_PASS && scans==6,"bad count before enumeration");
    p.warhead=92;
    Verify(run()==YR_B_PASS && scans==6,"unconfigured warhead");
    p.warhead=93;p.units=1;
    const auto fullSize=ops.struct_size;
    ops.struct_size=offsetof(YR_BOperationsV1,target_facts);
    Verify(run()==YR_B_PASS && scans==6,"truncated target facts before enumeration");
    ops.struct_size=fullSize;
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* f)->int32_t {
        f->owner={9,3,19};reinterpret_cast<YR_BTargetDetailsV1*>(f)->verses_nonzero=1;return 1;
    };
    Verify(run()==YR_B_PASS,"same owner ID with a changed slot is not a match");
    module.configure(module.user,&cfg,YR_TECHNO_AIRCRAFT,7,"Jet");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,24,"NoTrees");
    p.warhead=94;p.warhead_name="SELF";p.units=3;p.aircraft=1;
    p.at=[](uint32_t kind,int i,YR_TechnoRefV1* t)->int32_t {
        *t={19,uint64_t(30+i),kind==YR_TECHNO_AIRCRAFT ? 7 : i+20,int(kind)};
        if (kind==YR_TECHNO_AIRCRAFT) t->registration=40;
        return 1;
    };
    auto savedRead=reader.read;
    reader.read=[](const YR_TechnoRefV1* t,int,YR_TechnoSnapshotV1* snap)->int32_t {
        snap->type_index=t->kind==YR_TECHNO_AIRCRAFT ? 7 : t->id==21 ? 24 : 19;return YR_TECHNO_OK;
    };
    Verify(run()==YR_B_SET && a.value==YR_B_WORLD_AREA && a.count==3 &&
        a.selection[0].registration==30 && a.selection[1].registration==32 && a.selection[2].registration==40,
        "configured type order, native order within a type, exclusion wins");
    reader.read=nullptr;
    Verify(run()==YR_B_PASS,"typed filtering needs a reader");
    reader.read=savedRead;
    e.owner={};e.actor={};e.target={};
    p.at=[](uint32_t kind,int i,YR_TechnoRefV1* t)->int32_t {
        *t={uint64_t(i ? 20 : 19),uint64_t(40+i),19,int(kind)};return 1;
    };
    p.aircraft=0;p.units=2;
    Verify(run()==YR_B_PASS && !a.selection,"unowned mixed generations do not publish partial hits");
    p.units=0;
    Verify(run()==YR_B_SET && !a.count && !a.selection,"no stale bucket reuse");
    ops.actor=oldActor;ops.target_facts=oldFacts;
}
