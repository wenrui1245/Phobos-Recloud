// SPDX-License-Identifier: GPL-3.0-or-later
// N012. Candidate uses the building heap index. The upgrade callback is
// post-success only. The host checks the exact node again before writing.
int32_t __cdecl RebuildDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !e->owner.generation || e->owner.slot<0 || e->owner.id<=0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& p=e->data.plan;
    if (!s.rebuildNode || !s.upgradeNode || !s.rebuildBound || p.kind!=YR_TECHNO_BUILDING ||
        p.node<0 || p.candidate<0 || e->original!=e->current) return YR_B_PASS;
    if (e->stage==YR_B_NODE) {
        if (e->original!=1 || p.reserved!=1) return YR_B_PASS;
    } else if (e->stage==YR_B_UPGRADE_NODE) {
        if (e->original || p.reserved || e->type_index!=p.candidate) return YR_B_PASS;
    } else return YR_B_PASS;
    if (s.noRebuild.empty() || !s.noRebuild.contains(p.candidate)) return YR_B_PASS;
    out->value=e->stage==YR_B_UPGRADE_NODE;
    return YR_B_SET;
}
