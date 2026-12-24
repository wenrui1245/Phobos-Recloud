// SPDX-License-Identifier: GPL-3.0-or-later
// Nested in the post-hit fixture. Generate real state through each public
// callback so this test does not depend on any module save offsets.
{
    const auto normal=ops.asset;
    ops.asset=[](uint64_t gen,int kind,const char* name,int id)->int32_t {
        if (gen!=19) return -1;
        if (kind==YR_TYPE_WEAPON && !name && id==81) return 1;
        if (kind==YR_TYPE_WARHEAD && name && !strcmp(name,"POWER")) return 3;
        if (kind==YR_TYPE_BULLET && name && !strcmp(name,"<none>")) return 32;
        if (kind==YR_TYPE_WARHEAD && !name) return id-90;
        return kind==YR_TYPE_WEAPON && name && !strcmp(name,"GUN") ? 0:-1;
    };
    hit(92,10);
    const auto mark=word(module.user);
    hit(93,10);
    const auto arc=word(module.user);
    Verify(mark && arc!=mark,"nonempty mark and arc");
    YR_BFieldRulesV1 defaults{sizeof(defaults),1,4,500,90,90,0,255,0,.2,.1,1.,"POWER"};
    YR_BEventV1 field{sizeof(field)};field.stage=YR_B_FIELD_EMIT;
    field.type_index=81;field.position=position;field.owner=party;field.actor=attacker;field.tick=10;
    field.data.field={"SHORT",&defaults,80,2,19};
    r={sizeof(r)};
    Verify(radHooks[0](module.user,&field,&r)==YR_B_STOP && word(module.user)!=arc,"join live field");
    const auto irradiated=word(module.user);
    YR_BEventV1 art{sizeof(art)};art.stage=YR_B_IMPACT_STYLE;art.kind=YR_B_HIT_ART;
    art.owner=party;art.type_index=92;art.actor={19,121,19,YR_TECHNO_UNIT};art.data.scene.resource=18;
    r={sizeof(r)};
    Verify(impactHooks[0](module.user,&art,&r)==YR_B_STOP && word(module.user)!=irradiated,
        "join interval for a third actor");
    const auto mixedWord=word(module.user);
    std::vector<uint8_t> mixed(module.state_size),copy(module.state_size);
    Verify(module.save(module.user,mixed.data(),module.state_size) &&
        module.validate(module.user,mixed.data(),module.state_size),"save live field, loadout, path and interval");
    module.clear(module.user);
    Verify(!module.restore(module.user,mixed.data(),module.state_size,
        [](YR_SavedActorV1 v,YR_TechnoRefV1* a)->int32_t {
            if (v.id==19) return 0;
            *a={19,uint64_t(v.id+900),v.id,v.kind};return 1;
        }) && !word(module.user) && ask(0,11)==YR_B_PASS,"failed clock rebind clears preceding state");
    Verify(module.restore(module.user,mixed.data(),module.state_size,rebind),"restore all P08 segments");
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(word(module.user)==mixedWord && module.save(module.user,copy.data(),module.state_size) &&
        copy==mixed && module.validate(module.user,copy.data(),module.state_size),
        "all live P08 segments survive catalogue rebind in the same save");
    module.clear(module.user);
    ops.asset=normal;
}
