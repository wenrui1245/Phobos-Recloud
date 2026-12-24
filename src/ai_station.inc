// SPDX-License-Identifier: GPL-3.0-or-later
// X165. The host asks only during idle AI auto-repair, after radio
// acceptance and before distance comparison. type_index is the unit.
int32_t AutoRepairStation(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    if (s.noAutoRepair.empty() || !s.reader || e.original!=1 || e.current!=1 ||
        e.actor.kind!=YR_TECHNO_UNIT || e.target.kind!=YR_TECHNO_BUILDING ||
        !e.actor.registration || !e.target.registration || e.actor.id<=0 || e.target.id<=0 ||
        !e.owner.generation || e.actor.generation!=e.owner.generation ||
        e.target.generation!=e.owner.generation || e.owner.id<=0) return YR_B_PASS;
    YR_TechnoSnapshotV1 site{};
    if (s.reader->read(&e.target,YR_TECHNO_ANY_TYPE,&site)!=YR_TECHNO_OK ||
        site.strength<=0 || (site.flags&YR_TECHNO_IN_LIMBO) || site.owner_id!=e.owner.id ||
        !s.noAutoRepair.contains(site.type_index)) return YR_B_PASS;
    out.value=0;
    return YR_B_SET;
}
