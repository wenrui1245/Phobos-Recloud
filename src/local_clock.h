// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_ini.hpp"
#include "yrpp_b_api.h"
#include <climits>

namespace PhobosSimulation {
struct LocalClock {
    bool active{},adaptive{},custom{},spaces{},center{},hideEmpty{};
    void bind(const YR_SidebarConfigV2& cfg) noexcept {
        const auto player=[&](const char* key){return YRpp::Ini::FirstBool(cfg,YR_INI_PLAYER,"Phobos",key,false);};
        active=player("RealTimeTimers");
        adaptive=player("RealTimeTimers.Adaptive");
        custom=YRpp::Ini::FirstBool(cfg,YR_INI_RULES,"General","CustomGS",false);
        spaces=player("PreserveCSFWhitespace");
        center=YRpp::Ini::FirstBool(cfg,YR_INI_UI,"Sidebar","CenterPauseMenuBackground",false);
        hideEmpty=YRpp::Ini::FirstBool(cfg,YR_INI_UI,"LoadingScreen","DisableEmptySpawnPositions",false);
    }
    bool apply(const YR_BEventV1& e,YR_BReplyV1& out) const noexcept {
        if ((spaces && e.kind==YR_B_UI_CSF_SPACES) || (center && e.kind==YR_B_UI_CENTER_PAUSE) ||
            (hideEmpty && e.kind==YR_B_UI_HIDE_EMPTY)) {
            out.value=1;
            return true;
        }
        if (!active || e.kind!=YR_B_UI_TIMER_SECONDS || e.original<=0 ||
            unsigned(e.position.x)>1 || unsigned(e.instance)>6) return false;
        // Mix Hooks.Timers: MP 0/1 are 60/45 FPS; solo 0 is uncapped.
        const bool mp=e.position.x!=0;
        if (adaptive || (!mp && (!e.instance || custom))) {
            if (e.type_index<0) return false;
            const double seconds=e.original/((e.type_index ? e.type_index:1)/15.0);
            out.value=seconds>=INT_MAX ? INT_MAX:int(seconds);
        } else {
            constexpr int fps[]={60,45,30,20,15,12,10};
            const int rate=(!mp && e.instance==1) ? 60:fps[e.instance];
            const auto scaled=int64_t(e.original)*15/rate;
            out.value=scaled>INT_MAX ? INT_MAX:int(scaled);
        }
        return true;
    }
};
}
