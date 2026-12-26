// SPDX-License-Identifier: GPL-3.0-or-later
// Only explicit directional aliases. Exact types and earlier providers
// are accepted by the host before this callback. Never redirect production.
void BindRecruitAliases(State& s,const Rules& c,int kind,int index) noexcept {
    auto& policy=s.recruit;
    if (!policy.match || kind==YR_TECHNO_BUILDING) return;
    const uint64_t actual=uint64_t(index)*4+kind;
    try {
        std::unordered_set<int> wanted;
        // Each supplied token must be resolved once per configuration layer.
        // Share IndexTypes with spawn queues; no lookups by name in combat.
        YRpp::Ini::Read<4096>(c.ini,c.section,"TeamMember.ConsideredAs",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view text) {
                std::unordered_set<int> layer;
                if (!text.empty() && !IndexTypes(s)) return false;
                while (!text.empty()) {
                    const auto end=text.find(',');
                    const auto token=YRpp::Ini::Trim(text.substr(0,end));
                    if (token.empty() || token.size()>=128) return false;
                    const auto it=s.byName.find(Fold(token));
                    if (it!=s.byName.end() && it->second>=0 && it->second%4==kind &&
                        it->second/4!=index) layer.insert(it->second/4);
                    if (end==text.npos) break;
                    text.remove_prefix(end+1);
                    if (text.empty()) return false;
                }
                wanted.swap(layer);
                return true;
            });
        if (!wanted.empty()) policy.aliases.insert_or_assign(actual,std::move(wanted));
        else if (!policy.aliases.empty()) policy.aliases.erase(actual);
    } catch (...) { policy.aliases.erase(actual); }
}
int32_t __cdecl RecruitmentDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out))
        return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& policy=s.recruit;
    if (e->stage==YR_B_RECRUIT_MATCH && policy.match) {
        const auto requested=e->data.match.requested;
        if (unsigned(e->kind)>YR_TECHNO_AIRCRAFT || e->type_index<0 || requested<0 ||
            requested==e->type_index || policy.aliases.empty()) return YR_B_PASS;
        const auto it=policy.aliases.find(uint64_t(e->type_index)*4+e->kind);
        if (it==policy.aliases.end() || !it->second.contains(requested)) return YR_B_PASS;
        out->value=1;
        return YR_B_SET;
    }
    if (e->stage==YR_B_RECRUIT_CHECK && policy.check) {
        // FootClass has checked house, limbo, team, mission and RecruitableA.
        // Reject an unavailable candidate only; never override a prior veto.
        const auto& p=e->data.recruit;
        if (p.active==1 && p.strength>0 && !p.sinking && p.autocreate==1 &&
            !p.entering && !p.draining && !p.bunker && !p.locomotor) return YR_B_PASS;
        out->value=0;
        return YR_B_SET;
    }
    if (e->stage==YR_B_RECRUIT && policy.release && s.teamReady &&
        e->data.action.space==YR_B_SCRIPT_ID && e->actor.registration) {
        int value=policy.onRelease;
        if (e->kind==1 && e->data.action.waypoint>=0) {
            const auto it=policy.byTeam.find(e->data.action.waypoint);
            if (it!=policy.byTeam.end()) value=it->second;
        } else if (!policy.byTeam.empty()) return YR_B_PASS;
        // Old hosts retain the global-only fallback. Missing/negative rules
        // preserve the live member flag rather than making it recruitable.
        if (value<0) return YR_B_PASS;
        out->value=value>0;
        return YR_B_SET;
    }
    return YR_B_PASS;
}
