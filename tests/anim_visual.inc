// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 view{sizeof(view)};
    YR_BReplyV1 answer{};
    auto call=[&](uint32_t stage) {
        view.stage=stage;answer={sizeof(answer)};
        Verify(visual[stage]!=nullptr,"visual subscription");
        return visual[stage](module.user,&view,&answer);
    };
    view.data.scene.type_name="a";
    Verify(call(YR_B_EXTEND_FRAME)==YR_B_SET && answer.value==1,"offscreen clip");
    Verify(call(YR_B_ANCHOR)==YR_B_SET && answer.value==2,"ground anchor");
    Verify(call(YR_B_KEEP_ANIM)==YR_B_SET && answer.value==1,"preserve on temporary limbo");
    view.data.scene.type_name="stale";
    Verify(call(YR_B_ANCHOR)==YR_B_PASS,"stale name");
    view.data.anim_draw={};
    auto& d=view.data.anim_draw;
    d.name="A";d.tiled=1;d.observer=1;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.value==2,"observer exclusion even for all houses");
    d.observer=0;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.value==1 && answer.dx==17 &&
        answer.dy==1 && answer.count==3,"tile interval and transparency");
    d.frames=20;d.stage=4;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.count==2,"linear envelope and quantization");
    d.stage=8;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.count==4,"absolute frame before percentage");
    d.stage=20;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.count==3,"invalid end frame uses static alpha");
    d.stage=0;d.viewer={0,33,19};view.owner={1,55,19};view.kind=4;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.owner.id==55 && answer.vz==1. && answer.count==1,"lit owner remap");
    view.owner.generation=18;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && !answer.owner.generation,"old owner scheme refused");
    view.owner={};d.viewer={};view.kind=0;
    d.cloaked=1;d.tiled=0;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && !answer.dx && !answer.dy && answer.count==4,"cloaked alpha");
    d.translucent=1;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_PASS,"native translucent fade");
    view.kind=1;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.value==2,"no ghost in limbo");
    view.kind=2;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.value==2,"hidden owner");
    view.kind=0;view.type_index=1;d.name="B";d.tiled=1;
    view.actor={19,910,31,YR_TECHNO_UNIT};
    d.parent_owner={1,42,19};d.viewer={2,43,19};
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.value==2,"enemy cloak");
    d.sensed=1;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.value==2,"sensors do not bypass team");
    d.allied=1;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_PASS,"allied and malformed interval");
    view.actor={};view.target={19,911,32,YR_TECHNO_UNIT};d.invoker_allied=1;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.value==2,"N010 no inherited alliance from unverified invoker");
    view.target={};d.invoker_allied=0;d.allied=0;
    d.parent_owner=d.viewer;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_PASS,"N010 unattached owner remains visible");
    d.viewer.generation=20;
    Verify(call(YR_B_ANIM_DRAW)==YR_B_SET && answer.value==2,"stale viewer");
    view.kind=YR_B_ANIMATION;view.data.picture={};view.data.picture.frame=7;
    Verify(call(YR_B_SPRITE)==YR_B_PASS,"palette path denied");
    view.type_index=0;
    Verify(call(YR_B_SPRITE)==YR_B_SET && answer.value==7 && answer.dx==-11 &&
        answer.count==YR_B_PALETTE_FILE && !strcmp(answer.palette_file,"r~~~.pal"),"preserve frame and custom palette");
    view.data.picture.frame=-1;
    Verify(call(YR_B_SPRITE)==YR_B_PASS,"invalid frame");
    view.struct_size=sizeof(view)-1;
    Verify(call(YR_B_ANCHOR)==YR_B_PASS,"truncated event");
}
{
    YR_BEventV1 e{sizeof(e)};YR_BReplyV1 r{sizeof(r)};
    e.type_index=0;e.instance=17;e.kind=YR_B_ANIM_VOICE;e.stage=YR_B_VOICE;
    Verify(voice(module.user,&e,&r)==YR_B_STOP && r.value==0,"detached report without parent");
    e.type_index=1;
    Verify(voice(module.user,&e,&r)==YR_B_PASS,"unconfigured report");
    e.stage=YR_B_ANIM_HIT;e.owner={0,1,19};e.target={19,77,14,YR_TECHNO_UNIT};
    Verify(damageHit && damageHit(module.user,&e,&r)==YR_B_SET && r.value==8,"explicit animation house");
    e.type_index=0;
    Verify(damageHit(module.user,&e,&r)==YR_B_SET && r.value==7,"invoker then attachment and building");
    e.target={};
    Verify(damageHit(module.user,&e,&r)==YR_B_SET && r.value==15,"lost invoker keeps house");
}
