// SPDX-License-Identifier: GPL-3.0-or-later
// Only the ordered host catalog maps ore ordinals to INI section names.
// Bind once per configuration, never while growing ore or drawing radar.
void BindOreRules(State& s,const YR_SidebarConfigV2& cfg) {
    s.oreReady=true;
    if (!s.api->catalog) return;
    const int count=s.api->catalog(YR_CATALOG_TIBERIUM,-1,nullptr,0);
    if (count<=0 || count>65536) return;
    decltype(s.oreRules) rules(count);
    for (int i=0;i<count;++i) {
        char id[128]{};
        if (s.api->catalog(YR_CATALOG_TIBERIUM,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
        uint32_t enabled{};
        if (s.oreRamp && YRpp::Ini::Read<32>(cfg,id,"AllowRamps",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v) {return YRpp::Ini::Boolean(v,enabled);})==YRpp::Ini::Result::Applied)
            rules[i].ramp=int(enabled);
        if (s.oreColor) YRpp::Ini::Read<64>(cfg,id,"MinimapColor",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v) {
                std::array<int32_t,3> rgb{};
                if (!YRpp::Ini::Integers(v,rgb) || unsigned(rgb[0])>255 ||
                    unsigned(rgb[1])>255 || unsigned(rgb[2])>255) return false;
                rules[i].color=(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];
                return true;
            });
    }
    s.oreRules.swap(rules);
}

int32_t __cdecl OreRuleDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->kind!=0 || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (size_t(e->type_index)>=s.oreRules.size()) return YR_B_PASS;
    const auto& rule=s.oreRules[e->type_index];
    int value=-1;
    if (e->stage==YR_B_ORE_COLOR && s.oreColor) value=rule.color;
    if (e->stage==YR_B_ORE_RAMP && s.oreRamp && e->data.scene.frame>=1 &&
        e->data.scene.frame<=4) value=rule.ramp; // host validates both overlay images
    if (value<0) return YR_B_PASS;
    out->value=value;
    return YR_B_SET;
}
