// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedRow=row;
    const auto savedOrder=order;
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,0,"P04Interval");
    Verify(changeMask==YR_TRANSITION_HEALTH,"N070 impossible ammo interval must not subscribe to ammo checks");
    order.type_index=0;
    Verify(air[12](module.user,&order,&reply)==YR_B_PASS,"N070 no priority override from an impossible interval");
    row={sizeof(row),YR_TRANSITION_AMMO,savedRow.actor,27,2,-1,1,4,60,100};
    const int firstType=selectType();
    Verify(firstType==0,"N070 ammunition selects type zero");
    row.reason=YR_TRANSITION_HEALTH;row.type=firstType;
    Verify(selectType()==-1,"N071 new type does not reuse the old threshold");
    row.max_strength=120;
    Verify(selectType()==1,"N071 second stage checks the actual new maximum on the same actor");
    row.type=27;row.max_strength=100;
    Verify(selectType()==1,"N071 unsuccessful first stage keeps the original rule");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,29,"P04Site");
    Verify(changeMask==(YR_TRANSITION_AMMO|YR_TRANSITION_HEALTH),"N078 buildings do not subscribe to capture conversion");
    row.actor.kind=YR_TECHNO_BUILDING;row.type=29;row.reason=YR_TRANSITION_AMMO;row.ammo=0;
    Verify(selectType()==0,"N070 zero rounds and an inclusive maximum on a building");
    row.reason=YR_TRANSITION_HEALTH;row.strength=75;
    Verify(selectType()==1,"N071 building catalog and inclusive upper bound");
    row.reason=YR_TRANSITION_CAPTURE;row.previous_owner=1;row.previous_human=1;row.human=0;
    Verify(selectType()==-1,"N078 building capture cannot reuse a mobile conversion");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,29,"Wrong");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,0,"Wrong");
    row=savedRow;order=savedOrder;
    Verify(selectType()==0,"N078 independent mobile binding survives other type removals");
}
