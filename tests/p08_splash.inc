// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedAsset=ops.asset;
    const auto savedSurface=ops.surface;
    static bool deck;
    static int reads;
    deck=false;reads=0;
    ops.asset=[](uint64_t gen,int kind,const char* name,int id)->int32_t {
        return gen==19 && !name && kind==YR_TYPE_WARHEAD ? id-90:-1;
    };
    ops.surface=[](uint64_t gen,YR_BPointV1 at,YR_BSurfaceV1* tile)->int32_t {
        if (gen!=19 || at.x!=640) return 0;
        ++reads;tile->water=1;tile->bridge=deck;return 1;
    };
    module.clear(module.user);
    p08Art=true;
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    auto query=[&](int head,int flags)->const YR_BImpactStyleV1* {
        YR_BEventV1 e{sizeof(e)};e.stage=YR_B_IMPACT_STYLE;e.kind=YR_B_HIT_ART;
        e.position={640,640,0};e.owner={5,60,19};e.type_index=head;
        e.data.scene.resource=18;e.data.scene.layer=flags;
        YR_BReplyV1 out{sizeof(out)};
        return impactHooks[0](module.user,&e,&out)==YR_B_STOP ? out.impact_style:nullptr;
    };
    constexpr int ship=YR_B_WET_CELL|YR_B_CONVENTIONAL|YR_B_SURFACE_SHIP;
    auto* r=query(90,0);
    Verify(r && r->count==1 && r->animations[0]==1 && r->z_adjust==-41 &&
        r->scatter_min==0 && r->scatter_max==64 && !reads,"base list survives invalid map and uses global depth");
    r=query(90,YR_B_INVISIBLE_SHOT);
    Verify(r && r->scatter_min==32 && r->scatter_max==64 && !reads,"invisible land minimum");
    r=query(91,ship|YR_B_INVISIBLE_SHOT);
    Verify(r && r->scatter_min==16 && r->scatter_max==32 && !reads,"local disable and invisible maximum");
    Verify(!query(91,0),"reversed implied range stays native");
    r=query(91,YR_B_NATIVE_SPLASH);
    Verify((!r || (!r->count && r->mode==YR_B_ART_KEEP)) && !reads,"invalid explicit list cannot inherit global");
    deck=true;
    r=query(90,ship);
    Verify(r && r->count==1 && r->damage_step==25 && reads==1,"bridge retains land art");
    deck=false;
    const auto len=ops.struct_size;
    ops.struct_size=offsetof(YR_BOperationsV1,surface);
    Verify(!query(90,ship) && reads==1 && !word(module.user),"truncated surface is never called");
    ops.struct_size=len;
    r=query(90,ship);
    Verify(r && r->count==2 && r->animations[0]==1 && r->animations[1]==0 &&
        r->mode==YR_B_ART_ALL && r->scatter_min==0 && r->scatter_max==128 && reads==2,
        "uncovered ship uses the replacement global splash list once");
    std::vector<uint8_t> image(module.state_size);
    Verify(word(module.user) && module.save(module.user,image.data(),module.state_size) &&
        module.validate(module.user,image.data(),module.state_size),"ownerless inherited interval persists");
    r=query(90,YR_B_NATIVE_SPLASH);
    Verify(r && r->mode==YR_B_ART_OMIT && reads==2 && !word(module.user),"native water drains the same interval");
    p08Art=false;
    ops.surface=savedSurface;ops.asset=savedAsset;
    module.clear(module.user);
}
