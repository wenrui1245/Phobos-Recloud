// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "yrpp_ini.hpp"
#include <unordered_set>

namespace PhobosSimulation {
struct ParallelLines {
    uint64_t handle{};
    bool bound{},enabled{},navy{},blocked[4]{};
    std::unordered_set<uint64_t> restricted;
    void clear() noexcept {
        bound=enabled=false;
        restricted.clear();
    }
    static uint64_t key(unsigned kind,unsigned type) noexcept {return uint64_t(type)*4+kind;}
    void bind(const YR_SidebarConfigV2& cfg,const char* id,unsigned kind,int index) noexcept {
        if (!bound) {
            bound=true;
            const auto option=[&](const char* tag,bool fallback=false) {
                return YRpp::Ini::RulesFlag(cfg,"GlobalControls",tag,fallback);
            };
            enabled=option("AllowParallelAIQueues",true);
            if (!enabled) return; // host owns its native single queues
            blocked[YR_TECHNO_BUILDING]=option("ForbidParallelAIQueues.Building");
            blocked[YR_TECHNO_INFANTRY]=option("ForbidParallelAIQueues.Infantry");
            blocked[YR_TECHNO_AIRCRAFT]=option("ForbidParallelAIQueues.Aircraft");
            blocked[YR_TECHNO_UNIT]=option("ForbidParallelAIQueues.Vehicle");
            navy=option("ForbidParallelAIQueues.Navy");
        }
        if (!enabled) return;
        // Reuse the normal type binding visit. Only explicit bans allocate.
        try {
            if (YRpp::Ini::RulesFlag(cfg,id,"ForbidParallelAIQueues",false))
                restricted.insert(key(kind,index));
            else if (!restricted.empty()) restricted.erase(key(kind,index));
        } catch (...) { enabled=false; }
    }
    int32_t choose(const YR_BEventV1& e,YR_BReplyV1& out) const noexcept {
        const auto& p=e.data.plan;
        if (!enabled || !e.actor.registration || e.type_index<0 || unsigned(e.kind)>YR_TECHNO_BUILDING ||
            unsigned(p.kind)>YR_TECHNO_BUILDING || p.candidate<0 || unsigned(p.quantity)>1 ||
            unsigned(p.reserved)>1) return YR_B_PASS;
        // The lane belongs to the factory. A jumpjet can use an airfield
        // and must still look up its ban under the final vehicle type.
        const bool single=(e.kind==YR_TECHNO_UNIT && p.reserved) ? navy : blocked[e.kind];
        if (!single && restricted.empty()) return YR_B_PASS;
        out.value=(single || restricted.contains(key(p.kind,p.candidate))) ? 1 : 2;
        return YR_B_SET;
    }
};
}
