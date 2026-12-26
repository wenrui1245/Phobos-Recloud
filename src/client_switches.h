// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_ini.hpp"
#include "yrpp_b_api.h"
#include <array>

namespace PhobosClient {
// Private display choices. The host and the synchronized module never own
// these bits. A key is claimed only while its actual renderer is available.
enum Display : uint8_t { Damage=1, Range=2, Digital=4 };

inline uint32_t binding(const YR_SidebarConfigV2& cfg,const char* name) {
    int32_t code{};
    const auto status=YRpp::Ini::Read<64>(cfg,"Hotkey",name,YR_INI_PLAYER,YR_INI_PLAYER,
        [&](auto text){return YRpp::Ini::Integer(text,code) && code>0 && code<=65535;});
    return status==YRpp::Ini::Result::Applied ? uint32_t(code) : 0u;
}
inline bool allowed(const YR_SidebarConfigV2& cfg,const char* key,bool fallback=true) {
    uint32_t value=fallback;
    YRpp::Ini::Read<32>(cfg,"GlobalControls",key,YR_INI_RULES,YR_INI_MAP,
        [&](auto text){return YRpp::Ini::Boolean(text,value);});
    return value!=0;
}

// KEY text is borrowed for this callback only. Short hosts can still
// toggle the display. Localized strings need at most 127 UTF-16 reads.
inline void notifyDamage(const YR_BEventV1& e,bool on) noexcept {
    const auto& k=e.data.input;
    if (e.type_index<int(sizeof(k)) || !k.message) return;
    const auto* msg=k.localized ? k.localized(on ? "MSG:DisplayDamageOn" : "MSG:DisplayDamageOff") : nullptr;
    if (!msg || !*msg) {
        constexpr auto literal=[](const char* s) {
            std::array<uint16_t,40> out{};
            for (unsigned i=0;s[i];++i) out[i]=uint16_t(s[i]);
            return out;
        };
        static constexpr auto enabled=literal("Damage numbers display enabled.");
        static constexpr auto disabled=literal("Damage numbers display disabled.");
        msg=on ? enabled.data() : disabled.data();
    }
    unsigned length=0;
    while (length<127 && msg[length]) ++length;
    if (length && (msg[length-1]&0xfc00u)==0xd800u) --length;
    if (length) k.message(msg,length,90);
}

struct Switches {
    uint16_t damage{},range{},digital{};
    uint8_t defaults{},shown{};
    bool enabled(Display bit) const noexcept {return (shown&bit)!=0;}
    void reset() noexcept {shown=defaults;}
    void bind(const YR_SidebarConfigV2& cfg) {
        const auto player=[&](const char* name,Display bit) {
            uint32_t value=bit==Range ? uint32_t(YRpp::Ini::RulesFlag(cfg,"AudioVisual","ShowDesignatorRange",false)):0;
            YRpp::Ini::Read<32>(cfg,"Phobos",name,YR_INI_PLAYER,YR_INI_PLAYER,
                [&](auto text){return YRpp::Ini::Boolean(text,value);});
            return value ? int(bit) : 0;
        };
        const bool initial=YRpp::Ini::RulesFlag(cfg,"Phobos","DisplayDamageNumbers",false);
        const bool numbers=YRpp::Ini::FirstBool(cfg,YR_INI_PLAYER,"Phobos","DisplayDamageNumbers",initial);
        defaults=uint8_t((numbers ? int(Damage) : 0) | player("ShowDesignatorRange",Range) |
            player("DigitalDisplay.Enable",Digital));
        reset();
        const bool debug=YRpp::Ini::RulesFlag(cfg,"GlobalControls","DebugKeysEnabled",false);
        damage=YRpp::Ini::RulesFlag(cfg,"GlobalControls","DamageNumbersEnabled",debug) ? uint16_t(binding(cfg,"Display Damage Numbers")) : 0;
        range=allowed(cfg,"ToggleDesignatorRangeKeyEnabled") ? uint16_t(binding(cfg,"Toggle Designator Range")) : 0;
        digital=allowed(cfg,"ToggleDigitalDisplayKeyEnabled") ? uint16_t(binding(cfg,"Toggle Digital Display")) : 0;
    }
    unsigned matches(uint32_t key,uint8_t ready) const noexcept {
        if (!key || !ready) return 0;
        return ready & ((key==damage ? Damage : 0) | (key==range ? Range : 0) | (key==digital ? Digital : 0));
    }
    int press(const YR_BEventV1& e,uint32_t key,uint8_t ready,YR_BReplyV1& out) noexcept {
        const unsigned match=matches(key,ready);
        if (!match || (match&(match-1))) return YR_B_PASS;
        shown^=uint8_t(match);
        if (match==Damage) notifyDamage(e,enabled(Damage));
        out={sizeof(out)};
        out.value=YR_B_REPLACE; // zero refs consumes without changing selection
        return YR_B_SET;
    }
};
}
