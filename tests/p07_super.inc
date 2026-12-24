// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedAsset=ops.asset;
    static bool dummy=false;
    ops.asset=[](uint64_t generation,int kind,const char* name,int id)->int32_t {
        if (generation!=19 || !name || id!=-1) return -1;
        if (kind==YR_TYPE_WEAPON && !_stricmp(name,"Gun")) return 0;
        if (kind==YR_TYPE_WARHEAD && !_stricmp(name,"Blast")) return 1;
        if (kind==YR_TYPE_BULLET && dummy && !strcmp(name,"<none>")) return 6;
        return -1;
    };
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_TRIGGER_PLAN;e.kind=YR_B_AFTER_SUPER;e.owner={1,2,19};
    e.position={640,384,0};e.instance=51;e.data.trigger_plan.warhead=-1;
    YR_BReplyV1 a{};
    auto plan=[&](int slot) {
        a={sizeof(a)};e.type_index=slot;
        return hitOrdersHooks[0](module.user,&e,&a);
    };
    Verify(plan(0)==YR_B_SET && a.count==1 && a.actions && a.actions->action==YR_B_FULL_WEAPON &&
        !a.actions->index && a.actions->damage==53 && !a.actions->distance &&
        !a.actions->owner.generation && !a.actions->source.registration && !a.actions->target.registration,
        "committed super: weapon takes precedence with weapon damage and host attribution");
    e.data.trigger_plan.flags=YR_B_PLAN_DIRECT;
    Verify(plan(1)==YR_B_SET && a.count==1 && a.actions->action==(YR_B_SPLASH|YR_B_AT_PROVIDER) &&
        a.actions->index==1 && a.actions->damage==-7 && !a.actions->distance,
        "effect-only super keeps area mode, signed override and provider requirement");
    Verify(plan(2)==YR_B_PASS && !a.count,"missing default projectile cannot be guessed");
    dummy=true;
    Verify(plan(2)==YR_B_SET && a.count==1 && a.actions->action==YR_B_FULL_WARHEAD &&
        a.actions->distance==6 && a.actions->index==1 && !a.actions->damage,
        "default full warhead uses the resolved dummy and zero damage");
    Verify(plan(0)==YR_B_SET && !a.actions->distance,"next weapon clears previous projectile index");
    Verify(plan(51)==YR_B_PASS && !a.count,"live super ID is not a type slot");
    e.owner.generation=18;
    Verify(plan(0)==YR_B_PASS && !a.count,"expired launch cannot produce an action");
    e.owner.generation=19;e.instance=0;
    Verify(plan(1)==YR_B_PASS && !a.count,"invalid super identity");
    e.instance=51;ops.asset=nullptr;
    Verify(plan(0)==YR_B_PASS && !a.count,"missing resolver preserves native launch");
    dummy=false;ops.asset=savedAsset;
}
