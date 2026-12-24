// SPDX-License-Identifier: GPL-3.0-or-later
namespace MultiSlot {
void Bind(State& s,const Rules& c,int kind,int index) noexcept {
    const auto key=uint64_t(index)*4+kind;
    s.multiSlots.erase(key);
    if (!c.flag("MultiWeapon",0)) return;
    State::Slots r{};
    r.count=c.number("WeaponCount",0,0,INT_MAX);
    if (!r.count) return;
    r.count=std::min(r.count,127);
    r.select=std::min(r.count,c.number("MultiWeapon.SelectCount",2,0,INT_MAX));
    r.gattling=c.flag("IsGattling",0)!=0;
    r.gunner=c.flag("Gunner",0) && c.number("TurretCount",0,0,INT_MAX)>0;
    r.allowAA=c.flag("NoSecondaryWeaponFallback.AllowAA",0)!=0;
    // Slots here are zero-based. Stage each layer as a complete mask.
    YRpp::Ini::Read<2048>(c.ini,c.section,"MultiWeapon.IsSecondary",YR_INI_RULES,YR_INI_MAP,
        [&](auto text) {
            uint64_t bits[2]{};
            for (;;) {
                const auto comma=text.find(',');
                int n=-1;
                if (!Text::ParseInt(text.substr(0,comma),n) || n<0 || n>=r.count) return false;
                bits[n/64]|=uint64_t(1)<<(n%64);
                if (comma==text.npos) break;
                text.remove_prefix(comma+1);
            }
            r.listed=true;r.bits[0]=bits[0];r.bits[1]=bits[1];return true;
        });
    try {s.multiSlots.emplace(key,r);} catch (...) {}
}
int Secondary(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    if (s.multiSlots.empty() || !e.actor.registration || !e.actor.generation || e.instance!=e.actor.id ||
        e.actor.id<=0 || e.actor.generation!=e.owner.generation || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
        e.data.scene.resource<0) return YR_B_PASS;
    const auto it=s.multiSlots.find(uint64_t(e.type_index)*4+e.actor.kind);
    const int slot=e.data.scene.frame;
    if (it==s.multiSlots.end() || slot<0 || slot>=it->second.count) return YR_B_PASS;
    out.value=it->second.secondary(slot);
    return YR_B_SET;
}
// Called from P05 after explicit force rules. The active callback is the
// only place the host can inspect a concrete live slot without recursion.
int Select(const State& s,const YR_BEventV1& e,int index,YR_BReplyV1& out) noexcept {
    if (s.multiSlots.empty() || e.current>=0) return YR_B_PASS;
    const auto it=s.multiSlots.find(uint64_t(index)*4+e.actor.kind);
    if (it==s.multiSlots.end() || it->second.gattling || it->second.gunner) return YR_B_PASS;
    const auto& t=it->second;
    if (e.stage==YR_B_WEAPON) {
        if (e.target.generation!=e.actor.generation || !e.target.registration || e.target.id<=0 ||
            unsigned(e.target.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    } else if (e.stage!=YR_B_WEAPON_POINT || e.target.registration) return YR_B_PASS;
    if (t.select<2) {out.value=0;return YR_B_SET;}
    if (t.select==2 || e.stage!=YR_B_WEAPON || !s.ops ||
        s.ops->struct_size<offsetof(YR_BOperationsV1,candidate)+sizeof(s.ops->candidate) ||
        !s.ops->candidate) return YR_B_PASS;
    int first=-1;
    // Ammo, weapon and target eligibility can change between shots.
    // Probe each needed candidate once, without allocating a second list.
    for (int slot=0;slot<t.select;++slot) {
        YR_BCandidateV1 w{sizeof(w)};
        if (s.ops->candidate(slot,0,&w)!=1 || w.struct_size<sizeof(w) || w.weapon<0 ||
            w.warhead<0 || !w.can_fire || !w.has_ammo || w.never_use || !std::isfinite(w.versus) ||
            w.versus==0. || (w.target_air ? !w.anti_air:!w.anti_ground)) continue;
        if (first<0) first=slot;
        if (!w.target_air || t.allowAA || t.secondary(slot)) {out.value=slot;return YR_B_SET;}
    }
    if (first<0) return YR_B_PASS;
    out.value=first;
    return YR_B_SET;
}
}
