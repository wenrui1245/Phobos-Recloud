// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,82,"BadgeTank");
    YR_BEventV1 e{sizeof(e)};YR_BReplyV1 r{};
    const auto send=[&](unsigned stage) {
        e.stage=stage;r={sizeof(r)};
        const auto cb=stage==YR_B_BADGE ? badgeDraw:visual[stage];
        return cb ? cb(module.user,&e,&r) : -100;
    };
    e.actor={19,402,81,YR_TECHNO_UNIT};e.instance=81;e.type_index=82;e.owner={0,0,19};
    e.kind=sizeof(YR_BBadgeInputV1);
    e.data.badge={2,1,1,[]()->int32_t{return 3;}};
    Verify(send(YR_B_BADGE)==YR_B_SET && r.value==9 && r.badge && !strcmp(r.badge->image,"Full.shp") &&
        !strcmp(r.badge->palette,"ace.pal"),"size capped, weapon frame overrides passenger");
    e.kind=offsetof(YR_BBadgeInputV1,occupied);e.data.badge.weapon=0;
    Verify(send(YR_B_BADGE)==YR_B_SET && r.value==5 && !strcmp(r.badge->image,"Badge.shp"),"no borrowed size on old event");
    --e.kind;
    Verify(send(YR_B_BADGE)==YR_B_PASS,"truncated badge prefix");
    e.kind=sizeof(YR_BBadgeInputV1);
    e.owner.id=1;
    Verify(send(YR_B_BADGE)==YR_B_PASS,"no non-local badge leak");
    e.data.scene={};e.actor.kind=YR_TECHNO_BUILDING;
    Verify(send(YR_B_BADGE_POSITION)==YR_B_SET && !r.value,"unselected hidden");
    e.data.scene.flags=2;e.data.scene.resource=-3;
    Verify(send(YR_B_BADGE_POSITION)==YR_B_SET && r.value==1 && r.count==4 && r.dx==10 && r.dy==3,"hover and bracket");
}
