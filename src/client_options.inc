// SPDX-License-Identifier: GPL-3.0-or-later
// Resolve ordered [Sides] and [Colors] only at bind. A map may override
// an existing key without creating another registry entry.
struct ClientKeys {
    std::vector<std::string> names;
    std::unordered_set<std::string> known;
    bool failed{};
    static void __cdecl Visit(void* user,const char* key) noexcept {
        auto& self=*static_cast<ClientKeys*>(user);
        if (self.failed) return;
        if (!key || !*key || strnlen(key,128)>=128) {self.failed=true;return;}
        try {
            std::string folded(key);
            for (char& c:folded) if (c>='A' && c<='Z') c+=32;
            if (!self.known.emplace(std::move(folded)).second) return;
            if (self.names.size()>=4096) {self.failed=true;return;}
            self.names.emplace_back(key);
        } catch (...) {self.failed=true;}
    }
    void read(const YR_IniKeysV1& keys,const YR_SidebarConfigV2& c,const char* section) {
        keys.keys(c.context,YR_INI_RULES,section,Visit,this);
        keys.keys(c.context,YR_INI_MAP,section,Visit,this);
    }
};
void BindClient(State& s,const YR_SidebarConfigV2& ini) noexcept {
    auto& c=s.client;
    if (c.bound) return;
    c.bound=true;
    if (!s.entries || !s.entries->keys) return;
    try {
        char color[128]{};
        const bool blink=Rules{ini,"AudioVisual"}.text("TimerBlinkColorScheme",color)==Result::Applied;
        const bool unlimited=Rules{ini,"General"}.flag("SkirmishUnlimitedColors",0)!=0;
        // Share the ordered, deduplicated registry with timer blink.
        if (blink || unlimited) {
            ClientKeys list;
            list.read(*s.entries,ini,"Colors");
            if (!list.failed) {
                c.schemes=int(list.names.size())*2;
                c.playerColors.enabled=unlimited && c.schemes>0;
                if (blink) for (size_t i=0;i<list.names.size();++i)
                    if (!_stricmp(list.names[i].c_str(),color)) {c.blink=int(i)*2+1;break;}
            }
        }
        // Hash both outcome keys even if local notices were declined.
        ClientKeys sides;
        sides.read(*s.entries,ini,"Sides");
        if (sides.failed) return;
        for (size_t i=0;i<sides.names.size();++i) {
            const Rules side{ini,sides.names[i].c_str()};
            for (int lost=0;lost<=1;++lost) {
                YR_BNoticeV1 n{sizeof(n)};
                if (side.text(lost ? "IngameScore.LoseTheme" : "IngameScore.WinTheme",n.theme)==Result::Applied &&
                    s.notice && *n.theme && _stricmp(n.theme,"<none>") && _stricmp(n.theme,"none"))
                    c.music.emplace(int(i)*2+lost,n);
            }
        }
    } catch (...) {c.music.clear();c.blink=-1;}
}
int32_t __cdecl ClientNotice(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_NOTICE) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.notice) return YR_B_PASS;
    const auto& p=e->data.notice;
    if (e->kind==YR_B_FRAME_NOTICE) {
        if (local.skip<2 || p.fps<=0 || p.fps>=p.threshold) return YR_B_PASS;
        out->value=local.skip;
        return YR_B_SET;
    }
    if ((e->kind!=YR_B_WIN && e->kind!=YR_B_LOSS) || p.observer || p.relation!=YR_B_SELF ||
        unsigned(p.side)>=4096 || e->type_index!=p.side || !e->owner.generation ||
        p.viewer.slot!=e->owner.slot || p.viewer.id!=e->owner.id || p.viewer.generation!=e->owner.generation)
        return YR_B_PASS;
    const auto it=s.client.music.find(p.side*2+(e->kind==YR_B_LOSS));
    if (it==s.client.music.end()) return YR_B_PASS;
    out->notice=&it->second;
    out->value=1;
    return YR_B_SET;
}
