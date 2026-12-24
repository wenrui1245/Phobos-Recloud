// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto oldLength=ops.struct_size;
    const auto oldActions=actions.struct_size;
    const auto oldAsset=ops.asset;
    const auto oldSurface=ops.surface;
    const auto oldMembers=ops.members;
    const auto oldLight=ops.refresh_light;
    const auto oldHit=ops.field_hit;
    const auto oldLayer=ordered.ordered_layer;
    ops.struct_size=sizeof(ordered);
    actions.struct_size=sizeof(quickTable);
    ordered.ordered_layer=[](int,YR_BLayerRecordV1*)->int32_t{return 0;};
    static int refresh,surfaces,damage,hits;
    ops.asset=[](uint64_t gen,int kind,const char* name,int id)->int32_t {
        if (gen!=19) return -1;
        if (kind==YR_TYPE_WEAPON && !name && id==81) return 1;
        if (kind==YR_TYPE_WARHEAD && name && !strcmp(name,"POWER")) return 3;
        return -1;
    };
    ops.surface=[](uint64_t gen,YR_BPointV1,YR_BSurfaceV1* t)->int32_t {
        ++surfaces;t->height=0;return gen==19;
    };
    ops.members=[](uint64_t gen,YR_BPointV1 at,int deck,YR_BMemberV1* out,uint32_t n,uint32_t stride)->int32_t {
        if (deck || !n || gen!=19 || stride!=sizeof(*out) || at.x!=640 || at.y!=640) return 0;
        *out={{19,901,401,YR_TECHNO_INFANTRY},{1,2,19},0,0,0,0};return 1;
    };
    ops.refresh_light=[](uint64_t,uint64_t,int,int)->int32_t {++refresh;return YR_SIM_SAMPLED;};
    ops.field_hit=[](uint64_t token,const YR_BFieldHitV1* h,int* result)->int32_t {
        Verify(token==37 && h->target.id==401 && h->source.id==15 && h->owner.id==60,
            "N003 matching source and victim without local lighting");
        damage+=h->damage;++hits;*result=1;return YR_SIM_SAMPLED;
    };
    std::vector<uint8_t> image(module.state_size);
    auto fieldRun=[&](bool lit) {
        missing=false;registrations=0;refresh=surfaces=damage=hits=0;
        p08DenyLocal=lit ? 0:YR_B_FIELD_LIGHT;
        Verify(!hooks->connect(state,&registry) && radHooks[0] && radHooks[1] && bool(radHooks[2])==lit,
            "N003 local light refusal cannot suppress simulation subscriptions");
        calls.clear();
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&binding,YR_TECHNO_UNIT,19,"T");
        module.clear(module.user);
        YR_BFieldRulesV1 defaults{sizeof(defaults),1,4,500,90,90,0,255,0,.2,.1,1.,"POWER"};
        YR_BEventV1 e{sizeof(e)};e.stage=YR_B_FIELD_EMIT;
        e.type_index=81;e.position={640,640,0};e.owner={5,60,19};e.actor={19,111,15,YR_TECHNO_UNIT};
        e.data.field={"SHORT",&defaults,80,2,19};
        YR_BReplyV1 reply{sizeof(reply)};
        Verify(radHooks[0](module.user,&e,&reply)==YR_B_STOP,"N003 peer emits field");
        e.stage=YR_B_FIELD_LEVEL;reply={sizeof(reply)};
        Verify(radHooks[1](module.user,&e,&reply)==YR_B_SET && reply.value==80,"N003 paired deployed level");
        after(module.user,37,0);
        Verify(surfaces>0 && hits==1 && damage==40 && bool(refresh)==lit,"N003 same tick and optional refresh");
        Verify(module.save(module.user,image.data(),module.state_size) &&
            module.validate(module.user,image.data(),module.state_size),"N003 save with live radiation on both peers");
        const auto digest=word(module.user);
        module.clear(module.user);
        hooks->disconnect(state);
        Verify(!radHooks[0] && !radHooks[1] && !radHooks[2],"N003 no surviving field callbacks");
        return digest;
    };
    const auto withLight=fieldRun(true);
    const auto traceWithLight=calls;
    const auto initialImage=image;
    const auto steps=surfaces;
    Verify(withLight && fieldRun(false)==withLight && image==initialImage && calls==traceWithLight &&
        steps==surfaces,"N003 equal INI reads, terrain sampling, bytes and digest with and without light");
    p08DenyLocal=0;
    ops.asset=oldAsset;ops.surface=oldSurface;ops.members=oldMembers;
    ops.field_hit=oldHit;ops.refresh_light=oldLight;ordered.ordered_layer=oldLayer;
    ops.struct_size=oldLength;actions.struct_size=oldActions;
}
