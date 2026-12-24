// SPDX-License-Identifier: GPL-3.0-or-later
// Called in the existing type bind window. The host owns radio links,
// capacity, per-rider terrain checks and revocation on each rebind.
void BindBoarding(const YR_ActionsV1& actions,const Rules& type,const Rules& general,int kind) {
    constexpr auto enterKey="NoQueueUpToEnter";
    constexpr auto exitKey="NoQueueUpToUnload";
    constexpr auto distanceKey="NoQueueUpToEnter.BoardDistance";
    const bool building=kind==YR_TECHNO_BUILDING;
    int enter=general.flag(enterKey,-1);
    if (building) {
        enter=general.flag("NoQueueUpToEnter.Buildings",enter);
        const int leave=type.flag(exitKey,general.flag("NoQueueUpToUnload.Buildings",general.flag(exitKey,-1)));
        if (leave>=0) actions.movement(YR_MOVE_BUILDING_EXIT,leave);
    } else {
        constexpr auto key="AmphibiousUnload";
        const int water=type.flag(key,general.flag(key,-1));
        if (water>=0) actions.movement(YR_MOVE_AMPHIBIOUS_UNLOAD,water);
    }
    enter=type.flag(enterKey,enter);
    if (enter<0) return;
    // Old hosts decline the new key. Do not send them a building distance.
    if (building && actions.movement(YR_MOVE_BUILDING_ENTER,enter)!=1) return;
    if (enter) {
        const int distance=type.number(distanceKey,general.number(distanceKey,384,0,131072),0,131072);
        if (actions.fast_board(distance)!=1 && building)
            actions.movement(YR_MOVE_BUILDING_ENTER,-1);
    }
}
