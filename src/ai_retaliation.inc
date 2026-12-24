// SPDX-License-Identifier: GPL-3.0-or-later
// F185 covers all four responses. X161 only vetoes AI retaliation.
// The host supplies live victim control in instance, including campaign control.
int32_t __cdecl ProvokeDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_PROVOKE || e->kind<YR_B_RESPONSE_RETALIATE ||
        e->kind>YR_B_RESPONSE_ALERT || unsigned(e->instance)>1 || e->current!=1 || e->original!=1) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const bool ai=e->kind==YR_B_RESPONSE_RETALIATE && !e->instance && !s.suppressAI.empty();
    if (!s.provoke || !s.strikeReady || (!ai && s.warheads.nonprovocative.empty()) ||
        !e->owner.generation ||
        e->owner.slot<0 || e->owner.id<=0 || e->actor.generation!=e->owner.generation ||
        !e->actor.registration || e->actor.id<=0 || unsigned(e->actor.kind)>YR_TECHNO_BUILDING ||
        e->type_index<0) return YR_B_PASS;
    const int id=CombatOrdinal(s,*e,YR_TYPE_WARHEAD,e->type_index);
    if (id<0 || (!s.warheads.nonprovocative.contains(id) &&
        !(ai && s.suppressAI.contains(id)))) return YR_B_PASS;
    out->value=0;
    return YR_B_SET;
}
