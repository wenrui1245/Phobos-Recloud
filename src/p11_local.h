// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "yrpp_b_api.h"

namespace PhobosDisplay {
// The native skirmish hook offers a color entry and the current scheme
// count. RulesClass::Color_Schemes adds intensity 1 and 53 in that order.
// A missing key service, a non-paired registry or a consumed request keeps
// the native/custom scheme. Never remap observers or player slots here.
struct SkirmishColors {
    bool enabled{};
    int32_t answer(const YR_BEventV1& e,YR_BReplyV1& out,int schemes) const noexcept {
        if (!enabled || e.struct_size<sizeof(e) || out.struct_size<sizeof(out) ||
            e.stage!=YR_B_UI_OPTION || e.kind!=YR_B_UI_SCHEME ||
            e.original!=-1 || e.current!=-1 || schemes<=0 || (schemes&1) ||
            e.type_index!=schemes || e.instance<0 || e.instance>=schemes/2) return YR_B_PASS;
        out.value=e.instance*2+1;
        return YR_B_SET;
    }
};
// REMEMBER_RADAR is independent of the panel's pixel origin. Returning
// zero here leaves the marker intact and only suppresses camera recall.
struct RadarRecall {
    bool ignore{};
    void bind(const YR_SidebarConfigV2& cfg) noexcept {
        ignore=cfg.read && PhobosRules::Rules{cfg,"General"}.flag("IgnoreCenterMinorRadarEvent",0);
    }
    int32_t answer(const YR_BEventV1* e,YR_BReplyV1* out) const noexcept {
        if (!ignore || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
            e->stage!=YR_B_REMEMBER_RADAR) return YR_B_PASS;
        // Public event IDs passed by the host, in RadarEventType order.
        enum { Produced=6,Repaired=8,Infiltrated=9,Captured=10,Bridge=14,Abandoned=15 };
        switch (e->type_index) {
        case Produced: case Repaired: case Infiltrated:
        case Captured: case Bridge: case Abandoned:
            out->value=0;
            return YR_B_SET;
        default:
            return YR_B_PASS;
        }
    }
};
struct Radial {
    int mask=-1;
    template<class Parse>
    void bind(const YR_SidebarConfigV2& cfg,Parse house) noexcept {
        mask=-1;
        if (!cfg.read) return;
        try {
            int value=2; // AudioVisual default is allies, native control remains independent.
            const auto r=YRpp::Ini::Read<256>(cfg,"AudioVisual","RadialIndicatorVisibility",
                YR_INI_RULES,YR_INI_MAP,[&](auto text) {
                    const int parsed=house(text);
                    if (unsigned(parsed)>15) return false;
                    value=parsed;
                    return true;
                });
            if (r!=YRpp::Ini::Result::Invalid) mask=value;
        } catch (...) {}
    }
    int32_t answer(const YR_BEventV1* e,YR_BReplyV1* out) const noexcept {
        if (mask<0 || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
            e->stage!=YR_B_RING || e->original || unsigned(e->kind)>3 ||
            (e->data.scene.observer!=0 && e->data.scene.observer!=1)) return YR_B_PASS;
        // Only extend a native denial for a host-authorized visible building.
        // Power, ownership/control, radius and visibility stay with the engine.
        if (!e->data.scene.observer && !(mask&(1<<e->kind))) return YR_B_PASS;
        out->value=1;
        return YR_B_SET;
    }
};
struct Effects {
    bool light{},shake{};
    void bind(const YR_SidebarConfigV2& cfg) noexcept {
        *this={};
        const auto hide=[&](const char* tag) {
            uint32_t value=0;
            return cfg.read && YRpp::Ini::Read<24>(cfg,"Phobos",tag,YR_INI_PLAYER,YR_INI_PLAYER,
                [&](auto v){return YRpp::Ini::Boolean(v,value);})==YRpp::Ini::Result::Applied && value;
        };
        light=hide("HideLightFlashEffects");
        shake=hide("HideShakeEffects");
    }
    bool suppress(const YR_BEventV1* e,YR_BReplyV1* out) const noexcept {
        if (!e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
            e->stage!=YR_B_FLASH || !((light && e->kind==YR_B_COMBAT_LIGHT) ||
            (shake && e->kind==YR_B_SHAKE))) return false;
        out->value=0;
        return true;
    }
};
}
