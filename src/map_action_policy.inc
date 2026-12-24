// SPDX-License-Identifier: GPL-3.0-or-later
// Mix and Recya TAction/Hooks.cpp:33,118. The host validates the type,
// waypoint/cell and buildup art, then owns creation and failure cleanup.
int32_t __cdecl MapActionPolicy(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->type_index<0 || e->data.action.space!=YR_B_ACTION_ID || e->data.action.first!=1)
        return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto& action=e->data.action;
    if (s.animAction && e->stage==YR_B_ANIM_ACTION && action.number==41) {
        out->value=action.parameter==0; // IsInert = !Param3
        return YR_B_SET;
    }
    if (s.buildAction && e->stage==YR_B_BUILD_ACTION && action.number==125) {
        // The old Param3 switch was removed (Whats-New.md, parameter 53).
        out->value=1;
        return YR_B_SET;
    }
    return YR_B_PASS;
}
