// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,72,"Skater");
    YR_BEventV1 e{sizeof(e)};
    YR_BReplyV1 r{};
    e.actor={19,303,72,YR_TECHNO_INFANTRY};
    e.type_index=72;
    const auto send=[&](unsigned stage,int k) {
        e.stage=stage;e.kind=k;r={sizeof(r)};
        return visual[stage] ? visual[stage](module.user,&e,&r) : -100;
    };
    e.data.scene.resource=-1;
    Verify(send(YR_B_WAKE,YR_B_WALKING)==YR_B_SET && r.value==1,"walker explicit wake");
    Verify(send(YR_B_WAKE,YR_B_GRAPPLE)==YR_B_SET && !r.value,"grapple before type wake");
    Verify(send(YR_B_WAKE,YR_B_SINKING)==YR_B_SET && r.value==1,"sinking inherits type");
    e.data.scene.frame=1;
    Verify(send(YR_B_RANK_EFFECT,2)==YR_B_SET && r.count==3 && r.animations[0]==1 &&
        !r.animations[1] && r.animations[2]==1,"elite inherits weighted veteran list");
    Verify(send(YR_B_RANK_EFFECT,1)==YR_B_PASS,"no second promotion");
    e.actor.generation=24;
    Verify(send(YR_B_RANK_EFFECT,2)==YR_B_PASS,"expired promotee");
    e.actor.generation=19;
    e.data.water={1,4,22,0,4,6,6};
    Verify(send(YR_B_WATER_SEQUENCE,0)==YR_B_SET && r.value==1,"use land art");
    e.data.water.source_count=0;
    Verify(send(YR_B_WATER_SEQUENCE,0)==YR_B_PASS,"missing land art");
    e.actor.kind=YR_TECHNO_BUILDING;e.data.sparkle={24,2,5};
    Verify(send(YR_B_SPARKLES,0)==YR_B_SET && r.value==(YR_B_CENTER|YR_B_SLOTS),"slot union");
    e.data.sparkle.delay=0;
    Verify(send(YR_B_SPARKLES,0)==YR_B_PASS,"invalid interval");
    e.data.scene={};e.data.scene.type_name="DEBRIS1";e.data.scene.frame=-1;
    Verify(send(YR_B_TRAILER_DELAY,YR_B_DEBRIS)==YR_B_SET && r.value==6,"debris period");
    e.data.scene.resource=-1;
    Verify(send(YR_B_TRAILER_DELAY,YR_B_DEBRIS)==YR_B_PASS,"no trailer");
}
