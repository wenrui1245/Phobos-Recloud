// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 ev{sizeof(ev)};
    ev.stage=YR_B_IMPACT_STYLE;ev.type_index=94;ev.owner.generation=19;
    auto& scene=ev.data.scene;
    YR_BReplyV1 out{};
    auto art=[&](int kind) {
        ev.kind=kind;out={sizeof(out)};
        return impactHooks[0](module.user,&ev,&out)==YR_B_STOP ? out.impact_style : nullptr;
    };
    auto r=art(YR_B_HIT_ART);
    Verify(r && r->mode==YR_B_ART_ALL && r->count==2 && r->animations[0]==1 && r->animations[1]==0 &&
        r->z_adjust==-24 && r->scatter_min==32 && r->scatter_max==64,"ordered zero-damage effects at custom depth");
    scene.layer=YR_B_NATIVE_SPLASH|YR_B_WET_CELL;
    r=art(YR_B_WATER_ART);
    Verify(r && r->mode==YR_B_ART_DAMAGE && r->damage_step==35 && r->animations[0]==0 && r->animations[1]==1,
        "splash list uses 35 damage bands");
    r=art(YR_B_FRAGMENTS);
    Verify(r && r->mode==YR_B_ART_OMIT,"no wet debris");
    scene.layer=0;
    r=art(YR_B_FRAGMENTS);
    Verify(r && r->mode==YR_B_ART_PICK && r->count==2,"debris animations without voxel slots");
    scene.facing=2;
    r=art(YR_B_FRAGMENTS);
    Verify(r && r->mode==YR_B_ART_VOXELS && !r->repeat && r->count==2 && r->ranges[1].slot==1 &&
        r->ranges[1].minimum==2 && r->ranges[1].maximum==5,"limited slots extend last minimum");
    scene.facing=1;
    r=art(YR_B_FRAGMENTS);
    Verify(r && r->count==1 && r->repeat,"single slot repeats");
    ev.type_index=93;scene.resource=20;
    Verify(!art(YR_B_HIT_ART),"missing asset rejects entire list");
    ev.owner={};ev.type_index=94;ev.stage=YR_B_FLASH;ev.kind=YR_B_SHAKE;scene.type_name="SELF";
    scene.layer=1;scene.palette=0;
    Verify(impactHooks[1](module.user,&ev,&out)==YR_B_SET && !out.value,"offscreen shake suppressed");
    scene.palette=1;
    Verify(impactHooks[1](module.user,&ev,&out)==YR_B_PASS,"visible shake");
    ev.kind=YR_B_COMBAT_LIGHT;scene.palette=0;
    Verify(impactHooks[1](module.user,&ev,&out)==YR_B_PASS,"do not hide light");
}
