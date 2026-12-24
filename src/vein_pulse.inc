// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Misc/Hooks.VeinholeMonster.cpp:86 and Anim/Body.cpp:166.
// Damage on the final tick is independent of the termination decision.
int32_t __cdecl VeinPulse(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_CELL_PULSE || e->tick<0 ||
        e->instance<=0 || !e->data.pulse.veins) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    const bool direct=s.veinDirect && e->kind==YR_B_ANIM_DIRECT;
    if (!direct && e->kind!=YR_B_ANIM_TICK) return YR_B_PASS;
    const unsigned limit=direct ? YR_B_MAX_PULSE : YR_B_MAX_ACTIONS;
    const auto& p=e->data.pulse;
    if (!s.veinPulse || !s.strikeReady || s.veinWarhead<0 || !p.next || p.vein_damage==INT_MIN)
        return YR_B_PASS;
    YR_BOccupantV1 occupant{};
    int more=p.next(p.context,&occupant);
    if (unsigned(more)>1) return YR_B_PASS;
    const bool stop=!more || occupant.height>0 || p.overlay!=126 || p.frame<0x30 || p.ramp;
    s.veinHits.clear();
    if (!(e->tick&1)) {
        // The head determines lifetime, but each eligible ground occupant
        // takes one hit, in native cell order. No world query or allocation.
        // Decline a broken cursor or an overfull batch before publishing.
        for (unsigned visited=0;more;++visited) {
            if (more!=1 || visited>=YR_B_MAX_PULSE) return YR_B_PASS;
            const auto& target=occupant.techno;
            if (target.registration && target.generation && target.id>0 && occupant.height<=5 &&
                !occupant.immune_to_veins && !occupant.vein_proof) {
                YR_TechnoSnapshotV1 live{};
                if (s.reader->read(&target,YR_TECHNO_ANY_TYPE,&live)==YR_TECHNO_OK &&
                    live.strength>0 && !(live.flags&YR_TECHNO_IN_LIMBO)) {
                    if (s.veinHits.size()>=limit || s.veinHits.size()>=s.veinHits.capacity())
                        return YR_B_PASS;
                    auto& hit=s.veinHits.emplace_back();
                    hit.struct_size=sizeof(hit);
                    hit.action=YR_B_DIRECT;
                    hit.target=target;
                    hit.index=s.veinWarhead;
                    hit.damage=p.vein_damage;
                }
            }
            more=p.next(p.context,&occupant);
        }
    }
    out->value=stop;
    out->count=uint32_t(s.veinHits.size());
    out->actions=out->count ? s.veinHits.data() : nullptr;
    return YR_B_SET;
}
