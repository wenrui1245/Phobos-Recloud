// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "yrpp_ini.hpp"
#include <bit>
#include <climits>

namespace PhobosSimulation {
struct TeamDelay {
    enum Mode {Starting,Players,Allies,Enemies,Alive,AliveAllies,AliveEnemies,Off};
    uint64_t handle{};
    bool bound{};
    Mode mode{};
    std::array<int32_t,3> frames[8]{};
    void bind(const YR_SidebarConfigV2& ini) noexcept {
        mode=Starting;
        YRpp::Ini::Read<80>(ini,"General","TeamDelays.DynamicType",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v) {
                const auto is=[&](const char* name) {return
                    (v.size()==std::strlen(name) && !_strnicmp(v.data(),name,v.size()));};
                if (is("startingpoint")) mode=Starting;
                else if (is("playercount")) mode=Players;
                else if (is("ally") || is("allies")) mode=Allies;
                else if (is("enemy") || is("enemies")) mode=Enemies;
                else if (is("alivecount")) mode=Alive;
                else if (is("aliveally") || is("aliveallies")) mode=AliveAllies;
                else if (is("aliveenemy") || is("aliveenemies")) mode=AliveEnemies;
                else if (is("none")) mode=Off;
                else return false;
                return true;
            });
        // All eight contexts may become active as the roster changes.
        char name[]="TeamDelays.Count1";
        if (mode!=Off) for (int i=0;i<8;++i) {
            name[sizeof(name)-2]=char('1'+i);
            frames[i]={};
            YRpp::Ini::Read<128>(ini,"General",name,YR_INI_RULES,YR_INI_MAP,
                [&](auto text){return YRpp::Ini::Integers(text,frames[i]);});
        }
        bound=true;
    }
    // Host must honor explicit MapTeamDelay before dispatching TEAM_DELAY.
    int choose(const YR_BEventV1& e,YR_BReplyV1& out) const noexcept {
        const auto& p=e.data.plan;
        if (!handle || !bound || mode==Off || p.mode<=0 || p.starting_points<2 ||
            unsigned(p.difficulty)>=3 || unsigned(e.owner.slot)>=32 ||
            !e.owner.generation || e.owner.id<0) return YR_B_PASS;
        int n=p.starting_points;
        if (mode!=Starting) {
            const unsigned self=1u<<e.owner.slot;
            if (!(p.participants&self)) return YR_B_PASS;
            auto mask=p.participants;
            if (mode==Alive || mode==AliveAllies || mode==AliveEnemies) mask&=p.alive;
            if (mode==Allies || mode==AliveAllies) mask&=p.allies&~self;
            if (mode==Enemies || mode==AliveEnemies) mask&=~(p.allies|self);
            n=std::popcount(mask);
        }
        if (n<1 || n>8) return YR_B_PASS;
        const int value=frames[n-1][p.difficulty]; // Host AI_Difficulty: easy, normal, hard.
        if (value<=0 || value>INT_MAX/2) return YR_B_PASS;
        out.value=value;
        return YR_B_SET;
    }
};
}
