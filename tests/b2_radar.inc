// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 q{sizeof(q)};
    YR_BReplyV1 out{sizeof(out)};
    q.stage=YR_B_ECONOMY;q.kind=YR_B_ECON_JAM;q.type_index=54;q.instance=40;
    auto jam=[&](int receiver,int relation,int neutral=0) {
        q.position={receiver,relation,neutral};
        return air[46](module.user,&q,&out)==YR_B_SET ? out.value : -1;
    };
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,54,"Jammer");
    Verify(jam(0,1)==1 && jam(0,2)==1 && jam(0,4)==0 && jam(0,4,1)==1,"jam audience and neutral");
    Verify(jam(1,2)==0 && jam(2,1)==0 && jam(0,3)==-1 && jam(0,1,1)==-1,"jam receiver filters");
    q.instance=16;Verify(jam(0,1)==-1,"same ordinal other emitter class");
    q.kind=YR_B_ECON_JAM_STEP;q.actor={19,83,54,YR_TECHNO_UNIT};q.owner={1,2,19};
    q.tick=100;q.position={1000,25,2};
    auto sample=[&](int axis) {
        q.instance=axis;
        return air[46](module.user,&q,&out)==YR_B_SET ? out.value : -1;
    };
    Verify(sample(1)==-1 && sample(0)==1000 && sample(1)==25 && sample(2)==2,"initial jam sample");
    const auto digest=word(module.user);
    q.position={1300,50,7};q.tick=104;
    Verify(digest && sample(0)==1000 && sample(1)==25 && sample(2)==2 && word(module.user)==digest,
        "motion before jam deadline keeps all axes");
    std::vector<uint8_t> image(module.state_size);
    Verify(module.save(module.user,image.data(),module.state_size) &&
        module.validate(module.user,image.data(),module.state_size) &&
        !module.validate(module.user,image.data(),Save24::Cadence.begin),"jam snapshot and old layout");
    withJammer=image;
    image[Save24::Weapon.begin-1]=1;
    Verify(!module.validate(module.user,image.data(),module.state_size),"jam tail validation");
    image[Save24::Weapon.begin-1]=0;
    Verify(!module.restore(module.user,image.data(),module.state_size,
        [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) && !word(module.user),"expired jammer cleanup");
    Verify(module.restore(module.user,image.data(),module.state_size,
        [](YR_SavedActorV1 id,YR_TechnoRefV1* actor)->int32_t {
            *actor={19,84,id.id,id.kind};return 1;
        }) && word(module.user)==digest,"restore jam timing and stable digest");
    Verify(sample(-1)==-1 && word(module.user)==digest,"stale revoke cannot remove new emitter");
    q.actor.registration=84;
    Verify(sample(0)==1000 && sample(2)==2,"remaining interval after reload");
    q.tick=105;
    Verify(sample(0)==1300 && sample(1)==50 && sample(2)==7 && word(module.user)!=digest,"exact jam deadline");
    Verify(sample(-1)==-1 && !word(module.user),"revoke retires sample");
    Verify(sample(0)==1300,"register after owner change");
    onRetire(module.user,54);
    Verify(!word(module.user),"retirement retires sample");
    // Exercise the full bounded table, including failure and free-slot reuse.
    for (int id=1;id<=192;++id) {
        q.actor={19,uint64_t(id+90),id,YR_TECHNO_UNIT};
        Verify(sample(0)==1300,"jam capacity");
    }
    const auto full=word(module.user);
    q.actor={19,300,193,YR_TECHNO_UNIT};
    Verify(sample(0)==-1 && word(module.user)==full,"capacity cannot evict an active emitter");
    onRetire(module.user,1);
    Verify(sample(0)==1300,"reusable retired slot");
    module.clear(module.user);
    Verify(!word(module.user),"jam scenario cleanup");
    const auto originalReader=reader.read;
    static int radarOwner{},reads{};
    radarOwner=2;reads=0;
    reader.read=[](const YR_TechnoRefV1* ref,int,YR_TechnoSnapshotV1* data)->int32_t {
        ++reads;
        if (ref->generation!=19 || ref->registration!=83 || ref->id!=54) return YR_TECHNO_EXPIRED;
        *data={54,radarOwner,100,0};
        return YR_TECHNO_OK;
    };
    q.stage=YR_B_UI_OPTION;q.kind=YR_B_UI_STEALTH;
    q.actor={19,83,54,YR_TECHNO_UNIT};q.owner={1,2,19};
    auto hidden=[&](int viewer) {
        q.instance=viewer;
        return ui(module.user,&q,&out)==YR_B_SET ? out.value : -1;
    };
    auto& a=q.data.audience;
    a.subject=a.viewer=q.owner;a.relation=1;
    q.type_index=-1;Verify(hidden(1)==-1,"missing radar facts");
    q.type_index=1;Verify(hidden(1)==1 && hidden(2)==-1,"self and mismatched slot");
    a.viewer={2,4,19};a.relation=2;q.original=1;
    Verify(hidden(2)==1,"owner sees viewer as ally");
    a.relation=3;q.original=0;Verify(hidden(2)==0,"reverse-only alliance");
    q.type_index=3;Verify(hidden(2)==1,"neutral viewer");
    radarOwner=7;
    Verify(hidden(2)==-1,"captured radar actor cannot reuse old house audience");
    q.owner.id=7;a.subject=q.owner;
    Verify(hidden(2)==1,"new radar owner uses the current audience immediately");
    radarOwner=-1;
    Verify(hidden(2)==-1,"unowned radar actor cannot borrow previous mask");
    radarOwner=q.owner.id=2;a.subject=q.owner;
    const int checked=reads;
    q.type_index=5;Verify(hidden(2)==-1 && reads==checked,"spectator skips object lookup");
    q.type_index=3;a.viewer.id=0;
    Verify(hidden(2)==-1 && reads==checked,"invalid viewer skips object lookup");
    a.viewer.id=4;
    q.type_index=1;a.relation=0;Verify(hidden(2)==-1,"unknown relation");
    a.relation=2;++a.viewer.generation;Verify(hidden(2)==-1,"stale viewer");
    a.viewer=q.owner;a.relation=1;
    ++q.actor.generation;Verify(hidden(1)==-1,"stale radar subject");
    --q.actor.generation;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,54,"Wrong");
    Verify(hidden(1)==-1,"remove old stealth rule");
    reader.read=originalReader;
    q.stage=YR_B_ECONOMY;q.kind=YR_B_ECON_JAM;q.instance=40;
    Verify(jam(0,1)==-1 && !word(module.user),"forget emitter on rebind, no simulation state");
}
