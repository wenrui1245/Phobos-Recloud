// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "client_switches.h"

namespace PhobosClient {
// Only a local preference. The host independently verifies NOMOVE,
// offline mode, visibility, ownership and move/fire eligibility on click.
struct NoMove {
    uint16_t key{};
    bool guard{},initial{};
    void reset() noexcept {guard=initial;}
    void bind(const YR_SidebarConfigV2& cfg,bool allowSwitch) noexcept {
        uint32_t apply=1;
        YRpp::Ini::Read<32>(cfg,"Phobos","DefaultApplyNoMoveCommand",YR_INI_PLAYER,YR_INI_PLAYER,
            [&](auto text) {return YRpp::Ini::Boolean(text,apply);});
        // Mix DistributionMode.cpp:354 uses !ApplyNoMoveCommand.
        initial=!apply;
        reset();
        key=allowSwitch ? uint16_t(binding(cfg,"Switch No Move Command")) : 0;
    }
    int32_t click(const YR_BEventV1& e,YR_BReplyV1& out) const noexcept {
        constexpr int noMove=2; // ActionType::ACTION_NOMOVE
        if (!guard || e.original!=noMove || e.kind<0 || e.kind==noMove ||
            e.type_index<1 || unsigned(e.instance)>=unsigned(e.type_index) ||
            !e.owner.generation || e.owner.id<=0 || unsigned(e.owner.slot)>=32 ||
            !e.actor.registration || e.actor.id<=0 || unsigned(e.actor.kind)>YR_TECHNO_AIRCRAFT ||
            e.actor.generation!=e.owner.generation || !e.target.registration || e.target.id<=0 ||
            e.target.generation!=e.owner.generation || unsigned(e.target.kind)>YR_TECHNO_BUILDING ||
            e.target.registration==e.actor.registration || !e.data.click.test)
            return YR_B_PASS;
        out={sizeof(out)};
        out.value=2;
        return YR_B_SET;
    }
};

// A single click's distances must already be ordered by the host. Never
// synthesize candidates from the world, hover history or previous clicks.
struct Distribution {
    uint8_t spread=2,filter=2;
    bool enabled{},allies{},enemies{},wheel{};
    uint16_t holdKey{},spreadKey{},filterKey{};
    static uint8_t mode(const YR_SidebarConfigV2& cfg,const char* name) noexcept {
        int32_t v=2;
        YRpp::Ini::Read<32>(cfg,"Phobos",name,YR_INI_PLAYER,YR_INI_PLAYER,
            [&](auto text){return YRpp::Ini::Integer(text,v);});
        return uint8_t(v<0 ? 0 : v>3 ? 3 : v);
    }
    void bind(const YR_SidebarConfigV2& cfg) noexcept {
        *this={};
        if (!allowed(cfg,"AllowDistributionCommand",false)) return;
        enabled=true;
        spread=mode(cfg,"DefaultDistributionSpreadMode");
        filter=mode(cfg,"DefaultDistributionFilterMode");
        allies=allowed(cfg,"AllowDistributionCommand.AffectsAllies");
        enemies=allowed(cfg,"AllowDistributionCommand.AffectsEnemies");
        wheel=allowed(cfg,"AllowDistributionCommand.SpreadModeScroll");
        holdKey=uint16_t(binding(cfg,"Distribution Mode Hold Down"));
        if (allowed(cfg,"AllowDistributionCommand.SpreadMode"))
            spreadKey=uint16_t(binding(cfg,"Distribution Mode Spread"));
        if (allowed(cfg,"AllowDistributionCommand.FilterMode"))
            filterKey=uint16_t(binding(cfg,"Distribution Mode Filter"));
    }
    int radius(bool held,bool ally,bool airborne,int selection) const noexcept {
        return enabled && holdKey && held && !airborne && selection>1 && (ally ? allies : enemies) &&
            spread>0 && spread<=3 ? (2<<spread) : 0;
    }
    bool press(uint32_t k) noexcept {
        if (!k || k==holdKey || (k==spreadKey)==(k==filterKey)) return false;
        auto& m=k==spreadKey ? spread : filter;
        m=(m+1)&3;
        return true;
    }
    bool scroll(int direction,bool held) noexcept {
        if (!enabled || !holdKey || !wheel || !held || !direction) return false;
        if (direction>0) {if (spread<3) ++spread;}
        else if (spread) --spread;
        return true;
    }
    bool match(bool armor,bool kind,bool group,bool fakePair,bool otherNeutral,
               bool repair,bool sameGrinding) const noexcept {
        if (otherNeutral || (repair && !sameGrinding)) return false;
        return fakePair || !filter || (filter==1 ? armor : filter==2 ? kind : group);
    }
    // Mix's first candidate below the current quota wins. If every
    // eligible one is full, increase the quota and use the last eligible.
    // Call only on a borrowed per-click candidate set and within test's
    // 64-call bound. Counts live only for this click, never across frames.
    struct Quota {
        uint32_t limit=1,used[64]{};
        template<class Eligible> int choose(unsigned count,Eligible eligible) noexcept {
            if (!count || count>64) return -1;
            int last=-1;
            for (unsigned i=0;i<count;++i) {
                if (!eligible(i)) continue;
                if (used[i]<limit) {++used[i];return int(i);}
                last=int(i);
            }
            if (last>=0) {++limit;++used[last];}
            return last;
        }
    };
};
}
