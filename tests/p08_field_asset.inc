// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.clear(module.user);
    auto savedAsset=ops.asset;
    static int fieldProjectile;
    ops.asset=[](uint64_t gen,int kind,const char* name,int id)->int32_t {
        if (gen!=19) return -1;
        if (kind==YR_TYPE_WEAPON && !name && id==81) return 1;
        if (kind==YR_TYPE_WARHEAD && name && !strcmp(name,"POWER")) return 3;
        if (kind==YR_TYPE_BULLET && name && !strcmp(name,"<none>")) return fieldProjectile;
        return -1;
    };
    YR_BFieldRulesV1 defaults{sizeof(defaults),1,4,500,90,90,0,255,0,.2,.1,1.,"POWER"};
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_FIELD_EMIT;
    e.type_index=81;e.position={640,640,0};e.owner={5,60,19};e.actor={19,111,15,YR_TECHNO_UNIT};
    e.data.field={"SHORT",&defaults,80,2,19};
    YR_BReplyV1 reply{sizeof(reply)};
    fieldProjectile=31;
    Verify(radHooks[0](module.user,&e,&reply)==YR_B_PASS && !word(module.user),"substituted projectile rejected on emission");
    fieldProjectile=32;
    Verify(radHooks[0](module.user,&e,&reply)==YR_B_STOP,"matched detonation projectile accepted");
    std::vector<uint8_t> image(module.state_size);
    Verify(module.save(module.user,image.data(),module.state_size) &&
        module.validate(module.user,image.data(),module.state_size),"save and validate full detonation");
    withRadiation=image;
    const auto before=word(module.user);
    module.clear(module.user);
    Verify(before && module.restore(module.user,image.data(),module.state_size,
        [](YR_SavedActorV1 key,YR_TechnoRefV1* a)->int32_t{*a={19,333,key.id,key.kind};return 1;}),
        "restore live radiation for catalogue rebind");
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    std::vector<uint8_t> copy(module.state_size);
    Verify(word(module.user)==before && module.validate(module.user,image.data(),module.state_size) &&
        module.save(module.user,copy.data(),module.state_size) && image==copy,
        "same catalogue rebind retains radiation and stable source values");
    looping=false;
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(!word(module.user) && !module.validate(module.user,copy.data(),module.state_size),
        "reject a different detonation profile after rebind");
    looping=true;
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    image[Save24::Radiation.begin+16+52]^=1;
    Verify(!module.validate(module.user,image.data(),module.state_size),"substituted projectile rejected on load");
    ops.asset=savedAsset;
    module.clear(module.user);
}
