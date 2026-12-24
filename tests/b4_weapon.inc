// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 ev{sizeof(ev)};
    ev.owner={1,2,19};ev.instance=6;ev.type_index=80;
    YR_BReplyV1 a{sizeof(a)};
    auto run=[&](int i,int stage,int kind) {
        ev.stage=stage;ev.kind=kind;a={sizeof(a)};
        return extrasHooks[i](module.user,&ev,&a);
    };
    Verify(run(0,YR_B_BOMB_CENTER,1)==YR_B_SET && a.value==1,"detonation center");
    Verify(run(1,YR_B_BOMB_MARKER,1)==YR_B_SET && a.value==1,"same local marker center");
    Verify(run(1,YR_B_BOMB_MARKER,0)==YR_B_SET && !a.value,"weapon hides bomb");
    ev.type_index=-1;
    Verify(run(1,YR_B_BOMB_MARKER,0)==YR_B_SET && a.value==11,"default team and neutral");
    Verify(run(0,YR_B_BOMB_CENTER,0)==YR_B_PASS,"marker decision never affects simulation");
    ev.actor={19,44,8,YR_TECHNO_UNIT};ev.data.combat.weapon=80;
    Verify(run(2,YR_B_AMBIENT,0)==YR_B_SET && !a.value,"ambient excludes primary");
    ev.data.combat.weapon=81;
    Verify(run(2,YR_B_AMBIENT,0)==YR_B_PASS,"ordinary weapon");
    ev.type_index=4;ev.data.death={};
    Verify(run(3,YR_B_DEATH_GATE,YR_B_DEATH_CARGO)==YR_B_SET && !a.value,"passengers survive explosion gate");
    ev.actor.kind=YR_TECHNO_BUILDING;ev.data.death.building=1;ev.data.death.queued=18;
    Verify(run(3,YR_B_DEATH_GATE,YR_B_DEATH_EXPLODES)==YR_B_PASS,"queued construction");
    ev.data.death.mission=19;
    Verify(run(3,YR_B_DEATH_GATE,YR_B_DEATH_EXPLODES)==YR_B_SET && !a.value,"active selling");
}
