// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Building/Hooks.cpp:315-335. The host brackets just the imported
// building, not the entire map load (nested construction must still work).
int32_t __cdecl BuildingEntry(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->type_index<0 || unsigned(e->data.plan.preplaced)>1) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& entry=e->data.plan;
    if (e->stage==YR_B_NATURAL && s.naturalEntry && entry.preplaced) {
        out->value=0;
        return YR_B_SET;
    }
    // Imported IsToRepair is already decoded. The hook only controls the
    // extra assignment to true, so declining it preserves either map value.
    if (e->stage!=YR_B_REPAIR_ENTRY || !s.repairEntry || !s.repairBound || entry.mode)
        return YR_B_PASS;
    const int slot=e->owner.generation && e->owner.id>0 ? e->owner.slot : -1;
    if (!s.houseRepairs.get(slot).grant(entry.difficulty,s.repairBaseNodes,entry.mode,
            entry.preplaced,entry.repair,e->original,e->current)) return YR_B_PASS;
    out->value=1;
    return YR_B_SET;
}
