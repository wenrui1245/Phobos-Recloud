// SPDX-License-Identifier: GPL-3.0-or-later
// Mix SWType/FireSuperWeapon.cpp:44-63,447-489. Never use translated
// text, viewer state or local music preferences to choose simulation data.
namespace Conversion {int house(std::string_view);}
void BindSuperNotice(SuperNotices& s,const Rules& rules,int slot,bool subscribed) noexcept try {
    char theme[32]{};
    const bool music=rules.text("Music.Theme",theme)==Result::Applied;
    int mask=7,duration=0;
    if (music) {
        duration=rules.number("Music.Duration",0,0,INT_MAX);
        YRpp::Ini::Read<256>(rules.ini,rules.section,"Music.AffectedHouses",YR_INI_RULES,YR_INI_MAP,
            [&](auto value) {mask=Conversion::house(value);return mask>=0;});
        if (mask<0) mask=0;
    }
    // Four fixed audiences read once during the existing forward SW bind.
    const auto bind=[&](int audience,const char* message,const char* eva) {
        SuperNotices::Cue cue{};
        rules.text(message,cue.label);
        rules.text(eva,cue.data.eva);
        if (music && audience<3 && (mask&(1<<audience))) {
            std::memcpy(cue.data.theme,theme,sizeof(theme));
            cue.data.duration=duration;
        }
        if (subscribed && (cue.label[0] || cue.data.eva[0] || cue.data.theme[0]))
            s.cues.emplace(uint64_t(slot)*4+audience,cue);
    };
    bind(0,"Message.Activated.Owner","EVA.Activated.Owner");
    bind(1,"Message.Activated.Allies","EVA.Activated.Allies");
    bind(2,"Message.Activated.Enemies","EVA.Activated.Enemies");
    bind(3,"Message.LinkedSWAcquired","EVA.LinkedSWAcquired");
} catch (...) { /* local notification unavailable */ }

int32_t __cdecl SuperNotice(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_NOTICE || e->type_index<0 || !e->owner.generation || e->owner.id<0 ||
        (e->kind!=YR_B_SUPER_NOTICE && e->kind!=YR_B_LINK_NOTICE)) return YR_B_PASS;
    const auto& state=*static_cast<const State*>(user);
    const auto& n=e->data.notice;
    if (!state.notice || !state.strikeReady || n.viewer.generation!=e->owner.generation ||
        n.viewer.id<0 || n.relation<YR_B_SELF || n.relation>YR_B_ENEMY) return YR_B_PASS;
    const bool linked=e->kind==YR_B_LINK_NOTICE;
    if (linked && (n.observer || n.relation!=YR_B_SELF ||
        n.viewer.slot!=e->owner.slot || n.viewer.id!=e->owner.id)) return YR_B_PASS;
    const auto& cues=state.notifications.cues;
    const auto it=cues.find(uint64_t(e->type_index)*4+(linked ? 3:n.relation-1));
    if (it==cues.end()) return YR_B_PASS;
    const auto& cue=it->second.data;
    if (!cue.theme[0] && !cue.text[0] && !cue.eva[0]) return YR_B_PASS;
    out->notice=&cue;
    out->value=1;
    return YR_B_SET;
}
