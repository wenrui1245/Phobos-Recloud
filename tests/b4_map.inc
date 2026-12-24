// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 ev{sizeof(ev)};
    ev.type_index=93;ev.owner={1,2,19};ev.stage=YR_B_BLAST_SHAPE;
    YR_BReplyV1 a{sizeof(a)};
    Verify(mapEffectsHooks[1](module.user,&ev,&a)==YR_B_SET && a.value==(YR_B_BLAST_CYLINDER|YR_B_BLAST_SKIP_AIR),"blast shape");
    ev.stage=YR_B_MAP_IMPACT;
    ev.data.map_impact={"POWER",-1.,49,19};
    auto choose=[&](double v) {
        a={sizeof(a)};ev.data.map_impact.roll=v;
        return mapEffectsHooks[0](module.user,&ev,&a);
    };
    Verify(choose(-1)==YR_B_STOP && a.value==YR_B_REQUEST_ROLLS && !a.map_change,"request one synchronized sample");
    ev.current=YR_B_ROLLS_READY;
    Verify(choose(.249)==YR_B_SET && a.map_change->crate==8 && a.map_change->ambient==85 &&
        a.map_change->blue==110 && a.map_change->red==-1 && a.map_change->ore==4,"native slots and ore levels");
    Verify(a.map_change->green==88 && a.map_change->red==-1,
        "negative channel cancels an override, malformed channel retains the rules layer");
    Verify(choose(.25)==YR_B_SET && a.map_change->crate==18,"strict cumulative weight and zero slot");
    ev.data.map_impact.crate_count=18;
    Verify(choose(.25)==YR_B_SET && a.map_change->crate==-1,"short native table");
    ev.owner={};ev.current=0;ev.data.map_impact.damage=-10;
    Verify(choose(-1)==YR_B_SET && a.map_change->crate==-1 && a.map_change->ore==-1,"orphan by name no random");
}
