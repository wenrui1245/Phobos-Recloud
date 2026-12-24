// SPDX-License-Identifier: GPL-3.0-or-later
// These house decisions have no required type index. The host restricts
// each event to its own call site and validates all candidates.
int32_t HouseDecision(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    if (!e.owner.generation || e.owner.slot<0 || e.owner.id<=0 ||
        e.current!=e.original) return YR_B_PASS;
    if (e.kind==YR_B_ECON_FIRST_ALLY || e.kind==YR_B_ECON_DROP_NODE) {
        // X088 is a fallback permission, not a command to pick an ally.
        // X092 is issued only for an existing, strictly over-limit campaign
        // node. The host alone owns attempts, placement and removal.
        if (e.original!=0 || (e.kind==YR_B_ECON_FIRST_ALLY && !s.firstAlly))
            return YR_B_PASS;
        out.value=1;
    } else if (e.kind==YR_B_ECON_HUNT) {
        if (s.hunt || e.original!=1) return YR_B_PASS;
        out.value=0;
    } else if (e.kind==YR_B_ECON_KEEP_CENTER) {
        if (s.setCenter || e.original || e.actor.kind!=YR_TECHNO_BUILDING ||
            !e.actor.registration || e.actor.id<=0 || e.actor.generation!=e.owner.generation)
            return YR_B_PASS;
        out.value=1;
    } else return YR_B_PASS;
    return YR_B_SET;
}
