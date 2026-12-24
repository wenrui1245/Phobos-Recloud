// SPDX-License-Identifier: GPL-3.0-or-later
int32_t __cdecl AnimationDamageEvent(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->instance<0 || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& d=s.animDamage;
    if (!s.animsReady || size_t(e->type_index)>=d.types.size()) return YR_B_PASS;
    const auto policy=d.types[e->type_index];
    if (d.policy && e->stage==YR_B_ANIM_POLICY) {
        if (!policy) return YR_B_PASS;
        out->value=policy;
        return YR_B_SET;
    }
    if (!d.hit || e->stage!=YR_B_ANIM_HIT) return YR_B_PASS;
    // Legacy credit only. Never infer the original house from today's
    // owner of an invoker that may have been captured or destroyed.
    const bool invoker=(policy&YR_B_ANIM_BY_INVOKER)!=0;
    const bool house=e->owner.generation && e->owner.slot>=0 && e->owner.id>0;
    if (!invoker && !house) return YR_B_PASS;
    const bool live=e->target.registration && e->target.generation &&
        (!e->owner.generation || e->target.generation==e->owner.generation);
    out->value=(invoker ? 7 : 0) | (house && (!invoker || !live) ? 8 : 0);
    return YR_B_SET;
}
