// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(radHooks[0] && radHooks[1] && radHooks[2],"radiation subscriptions");
    auto oldLayer=ordered.ordered_layer;
    ordered.ordered_layer=[](int,YR_BLayerRecordV1*)->int32_t{return 0;};
    auto oldAsset=ops.asset;
    auto oldSurface=ops.surface;
    auto oldMembers=ops.members;
    auto oldHit=ops.field_hit;
    auto oldLight=ops.refresh_light;
    static int refresh,reads,foot,building,ownerOnly,largest;
    refresh=reads=foot=building=ownerOnly=largest=0;
    ops.asset=[](uint64_t gen,int kind,const char* name,int id)->int32_t {
        if (gen!=19) return -1;
        if (kind==YR_TYPE_WEAPON && !name) return id==81 ? 1 : id==80 ? 0 : -1;
        if (kind==YR_TYPE_WARHEAD && name && !strcmp(name,"POWER")) return 3;
        return -1;
    };
    ops.surface=[](uint64_t gen,YR_BPointV1,YR_BSurfaceV1* v)->int32_t {
        v->height=0;return gen==19;
    };
    ops.refresh_light=[](uint64_t token,uint64_t g,int,int)->int32_t {
        Verify(token==37 && g==19,"authorized field refresh");++refresh;return YR_SIM_SAMPLED;
    };
    ops.members=[](uint64_t g,YR_BPointV1 point,int deck,YR_BMemberV1* v,uint32_t n,uint32_t stride)->int32_t {
        Verify(g==19 && n>=3 && stride==sizeof(*v),"field sampling");
        ++reads;
        if (deck) return 0;
        v[0]={{19,900,400,YR_TECHNO_BUILDING},{1,2,19},0,0,1,0};
        if (point.x!=640 || point.y!=640) return 1;
        v[1]={{19,901,401,YR_TECHNO_INFANTRY},{1,2,19},0,0,0,0};
        v[2]={{19,902,402,YR_TECHNO_UNIT},{1,2,19},0,0,0,1};
        return 3;
    };
    ops.field_hit=[](uint64_t token,const YR_BFieldHitV1* h,int* result)->int32_t {
        Verify(token==37 && h->action==YR_B_DIRECT && h->warhead==3 && h->projectile==-1 &&
            h->owner.id==60 && h->expected.id==2 && !h->deck && h->damage>0,"field settlement identity");
        if (h->source.registration) Verify(h->source.id==15 || h->source.id==16,"emitter identity");
        else ++ownerOnly;
        if (h->target.id==400) ++building;
        else {
            Verify(h->target.id==401,"immune occupant skipped");++foot;largest=(std::max)(largest,h->damage);
        }
        *result=1;return YR_SIM_SAMPLED;
    };
    module.clear(module.user);
    YR_BFieldRulesV1 defaults{sizeof(defaults),1,4,500,90,90,0,255,0,.2,.1,1.,"POWER"};
    YR_BEventV1 e{sizeof(e)};
    e.type_index=81;e.position={640,640,0};e.owner={5,60,19};e.actor={19,111,15,YR_TECHNO_UNIT};
    e.data.field={"SHORT",&defaults,80,2,19};
    YR_BReplyV1 a{};
    auto ask=[&](int i) {
        e.stage=i==0 ? YR_B_FIELD_EMIT : i==1 ? YR_B_FIELD_LEVEL : YR_B_FIELD_LIGHT;
        a={sizeof(a)};return radHooks[i](module.user,&e,&a);
    };
    const auto size=ops.struct_size;
    ops.struct_size=offsetof(YR_BOperationsV1,field_hit);
    Verify(ask(0)==YR_B_PASS && !word(module.user),"short ops keep native radiation");
    ops.struct_size=size;
    defaults.struct_size--;
    Verify(ask(0)==YR_B_PASS,"short emission defaults");
    defaults.struct_size++;
    Verify(ask(0)==YR_B_STOP && a.value==1 && word(module.user) && ask(1)==YR_B_SET && a.value==80,
        "custom rad type and integer spread");
    Verify(ask(0)==YR_B_STOP && ask(1)==YR_B_SET && a.value==100,"same invoker accumulation capped");
    after(module.user,37,0);
    Verify(foot==1 && building==1 && largest==50 && reads==18 && refresh==9,
        "one footprint cap and one center hit, ground and bridge only inside disk");
    Verify(ask(2)==YR_B_SET && a.field_light && a.field_light->ambient==100 && a.field_light->blue==1000 &&
        !a.field_light->green && !a.field_light->red,"full centre tint is independent of ambient intensity");
    e.position.x+=256;
    Verify(ask(2)==YR_B_SET && a.field_light && a.field_light->ambient==50 && a.field_light->blue==500,
        "half-radius colour and ambient each attenuate once");
    e.position.x-=256;
    after(module.user,37,1);after(module.user,37,2);after(module.user,37,3);
    Verify(reads==18 && refresh==9,"nothing sampled between scheduled ticks");
    const auto digest=word(module.user);
    std::vector<uint8_t> image(module.state_size);
    Verify(module.save(module.user,image.data(),module.state_size) &&
        module.validate(module.user,image.data(),module.state_size) &&
        !module.validate(module.user,image.data(),Save24::Weapon.begin),"field round trip and reject old block");
    constexpr uint32_t at=Save24::Radiation.begin;
    {
        // Restore populated adjacent sections. A late failure must also remove
        // the already rebound weapon timeline and the field query index.
        const auto bind=[](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {
            *out={19,uint64_t(900+id.id),id.id,id.kind};return 1;
        };
        Verify(at==Save24::Radiation.begin && withHistory.size()==image.size() &&
            module.restore(module.user,withHistory.data(),module.state_size,bind),"W91 weapon section alone");
        const auto weaponDigest=word(module.user);
        auto both=withHistory;
        std::memcpy(both.data()+at,image.data()+at,Save24::Radiation.bytes);
        Verify(weaponDigest && digest && module.validate(module.user,both.data(),module.state_size) &&
            !module.validate(module.user,both.data(),Save24::Radiation.begin) && !module.validate(module.user,both.data(),Save24::LegacyPreWeaponBytes) &&
            module.restore(module.user,both.data(),module.state_size,bind) &&
            word(module.user)==(weaponDigest^digest) && ask(1)==YR_B_SET && a.value==100,
            "W91 combined sections and exact length");
        auto again=image;
        Verify(module.save(module.user,again.data(),module.state_size) && both==again,"W91 canonical round trip");
        both[Save24::Meal.begin-1]=1;
        Verify(!module.validate(module.user,both.data(),module.state_size) &&
            word(module.user)==(weaponDigest^digest) &&
            !module.restore(module.user,both.data(),module.state_size,bind) &&
            !word(module.user) && ask(1)==YR_B_PASS,"W91 late invalid field clears weapon section");
        both[Save24::Meal.begin-1]=0;
        Verify(module.restore(module.user,both.data(),module.state_size,bind) &&
            !module.restore(module.user,both.data(),module.state_size,
                [](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {
                    if (id.id==15) return 0;
                    *out={19,113,id.id,id.kind};return 1;
                }) && !word(module.user) && ask(1)==YR_B_PASS,
            "W91 late actor rebind failure clears both sections");
    }
    image[at]^=1;
    Verify(!module.validate(module.user,image.data(),module.state_size),"radiation version");
    image[at]^=1;image[at+16+60]=1;
    Verify(!module.validate(module.user,image.data(),module.state_size),"reserved radiation bytes");
    image[at+16+60]=0;
    image[at+16+48]^=1;
    Verify(!module.validate(module.user,image.data(),module.state_size),"reject substituted radiation warhead");
    image[at+16+48]^=1;
    Verify(!module.restore(module.user,image.data(),module.state_size,
        [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) && !word(module.user) && ask(1)==YR_B_PASS,
        "failed emitter rebind clears fields");
    Verify(module.restore(module.user,image.data(),module.state_size,
        [](YR_SavedActorV1 id,YR_TechnoRefV1* ref)->int32_t{*ref={19,999,id.id,id.kind};return 1;}) &&
        word(module.user)==digest,"stable descriptor ignores registration");
    after(module.user,37,4);
    Verify(foot==2 && building==2 && !ownerOnly,"global interval wins over custom delay");
    onRetire(module.user,15);
    after(module.user,37,8);
    Verify(ownerOnly==2 && foot==3 && building==3,"dead invoker keeps only house");
    e.tick=10;after(module.user,37,10);
    Verify(ask(2)==YR_B_SET && a.field_light->ambient==90 && a.field_light->blue==900 &&
        ask(1)==YR_B_SET && a.value==90,"independent colour and level decay after restore");
    e.tick=100;after(module.user,37,100);
    Verify(ask(1)==YR_B_PASS && ask(2)==YR_B_PASS && !word(module.user),"expiry clears light and digest");
    e.tick=104;e.data.field.radius=0;
    Verify(ask(0)==YR_B_STOP && ask(1)==YR_B_PASS,"zero radius does not match deploy spread two");
    e.actor={19,112,16,YR_TECHNO_UNIT};
    e.data.field.level=60;
    Verify(ask(0)==YR_B_STOP,"second invoker keeps distinct credit");
    foot=building=reads=0;after(module.user,37,104);
    Verify(foot==2 && building==2 && reads==2,"overlap per-type cap with one occupancy read per deck");
    Verify(ask(2)==YR_B_SET && a.field_light->ambient==140 && a.field_light->blue==2000,
        "overlap accumulates unscaled colour from each site");
    e.tick=164;after(module.user,37,164);
    Verify(ask(2)==YR_B_SET && a.field_light->ambient==20 && a.field_light->blue==250,
        "removing the short site leaves the older tint intact");
    e.tick=184;after(module.user,37,184);
    Verify(ask(2)==YR_B_PASS,"overlap expiry removes all channels");
    module.clear(module.user);
    e.tick=104;
    e.type_index=80;e.data.field.weapon_name="Gun";
    Verify(ask(0)==YR_B_STOP && ask(1)==YR_B_PASS,"missing deploy spread cannot select a zero-radius site");
    after(module.user,37,104);
    Verify(ownerOnly==4,"base radiation credits house only");
    module.clear(module.user);
    Verify(!word(module.user) && ask(2)==YR_B_PASS,"clear local and persisted contributions");
    // The deployed emitter uses a low light factor with strong colour. A
    // raised tile outside the dose sphere still sees its horizontal light.
    const auto levelSurface=ops.surface;
    ops.surface=[](uint64_t gen,YR_BPointV1 p,YR_BSurfaceV1* v)->int32_t {
        v->height=p.x==640+4*256 && p.y==640 ? 2048 : 0;return gen==19;
    };
    const auto levelMembers=ops.members;
    static bool summit;
    summit=false;
    ops.members=[](uint64_t,YR_BPointV1 p,int,YR_BMemberV1*,uint32_t,uint32_t)->int32_t {
        if (p.x==640+4*256 && p.y==640) summit=true;
        return 0;
    };
    e.data.field.radius=8;e.data.field.level=300;
    Verify(ask(0)==YR_B_STOP,"eight-cell field emitted");
    after(module.user,37,104);
    Verify(ask(2)==YR_B_SET && a.field_light && a.field_light->ambient==30 &&
        !a.field_light->red && a.field_light->green==980 && a.field_light->blue==603,
        "low ambient preserves full field colour");
    e.position.x+=4*256;
    Verify(ask(2)==YR_B_SET && a.field_light->ambient==15 &&
        a.field_light->green==490 && a.field_light->blue==301 && !summit,
        "elevation affects the dose but not horizontal light");
    e.position.x+=4*256;
    Verify(ask(2)==YR_B_PASS,"no light beyond the spread");
    e.position.x-=8*256;
    e.tick=374;after(module.user,37,374);
    Verify(ask(2)==YR_B_SET && !a.field_light->ambient &&
        a.field_light->green==98 && a.field_light->blue==60,"tint survives a zero ambient step");
    e.tick=404;after(module.user,37,404);
    Verify(ask(2)==YR_B_PASS && !word(module.user),"last tint expires");
    module.clear(module.user);
    ops.surface=levelSurface;ops.members=levelMembers;
    e.tick=104;e.data.field.radius=0;
    e.type_index=81;e.data.field.weapon_name="SHORT";e.actor={19,123,15,YR_TECHNO_UNIT};
    e.data.field.level=32;
    Verify(ask(0)==YR_B_STOP,"actual emitted radius zero");
    e.data.field.radius=2;e.data.field.level=54;
    Verify(ask(0)==YR_B_STOP,"same center, distinct radius");
    e.data.field.radius=0;
    Verify(ask(1)==YR_B_SET && a.value==54,"deployed check selects configured spread despite absent query radius");
    module.clear(module.user);
    e.position.x=128;
    for (int i=0;i<256;++i) {
        Verify(ask(0)==YR_B_STOP,"fill independent site slots");
        e.position.x+=256;
    }
    auto full=word(module.user);
    Verify(ask(0)==YR_B_PASS && word(module.user)==full,"full book declines without partial mutation");
    e.position.x=128;
    Verify(ask(0)==YR_B_STOP && ask(1)==YR_B_PASS,"merge remains possible at capacity, mismatched radius ignored");
    module.clear(module.user);
    ordered.ordered_layer=oldLayer;
    ops.asset=oldAsset;ops.surface=oldSurface;ops.members=oldMembers;ops.field_hit=oldHit;ops.refresh_light=oldLight;
}
