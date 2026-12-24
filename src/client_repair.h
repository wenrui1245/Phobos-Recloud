// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "module_input.h"
#include "yrpp_b_api.h"
#include <cstring>

namespace PhobosSimulation {
// General.ExtendedPlayerRepair is opt-in. Every house starts with repair
// on. Only the synchronized sender can turn it off for their own house.
// Keep the stable house ID, never a borrowed pointer or runtime generation.
struct Repair {
    static constexpr uint32_t slots=32,bytes=slots*sizeof(int32_t)+sizeof(uint64_t);
    static constexpr auto mask=ModuleInput::Bit(ModuleInput::AutoRepair);
    bool enabled{};
    int32_t stopped[slots]{};
    uint64_t digest{};

    static uint64_t contribution(uint32_t slot,int32_t id) noexcept {
        if (!id) return 0;
        uint64_t x=(uint64_t(slot)<<32)|uint32_t(id);
        x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;
        x=(x^(x>>27))*0x94d049bb133111ebull;
        return x^(x>>31);
    }
    static ModuleInput::Command Key(bool active,const YR_SyncInputV1& in) noexcept {
        return active && in.key==YR_B_INPUT_REPAIR && !in.modifiers ?
            ModuleInput::AutoRepair : ModuleInput::None;
    }
    void Execute(const YR_SyncNoticeV1& n) noexcept {
        if (!enabled || unsigned(n.source_slot)>=slots || n.source_id<=0) return;
        auto& previous=stopped[n.source_slot];
        digest^=contribution(n.source_slot,previous);
        previous=previous==n.source_id ? 0 : n.source_id;
        digest^=contribution(n.source_slot,previous);
    }
    int32_t query(const YR_BEventV1& e,YR_BReplyV1& reply) const noexcept {
        const auto& h=e.owner;
        if (!enabled || unsigned(h.slot)>=slots || h.id<=0 || !h.generation ||
            e.original!=-1 || e.current!=-1) return YR_B_PASS;
        if (e.stage==YR_B_ECONOMY && (e.actor.kind!=YR_TECHNO_BUILDING ||
            !e.actor.registration || e.actor.id<=0 || e.actor.generation!=h.generation)) return YR_B_PASS;
        reply.value=stopped[h.slot]!=h.id;
        return YR_B_SET;
    }
    void clear() noexcept {
        std::memset(stopped,0,sizeof(stopped));
        digest=0;
    }
    bool save(uint8_t* p) const noexcept {
        std::memcpy(p,stopped,sizeof(stopped));
        std::memcpy(p+sizeof(stopped),&digest,sizeof(digest));
        return true;
    }
    static bool read(const uint8_t* p,bool supported,Repair* result=nullptr) noexcept {
        uint64_t expected{},sum{};
        std::memcpy(&expected,p+sizeof(stopped),sizeof(expected));
        // Once per validate/restore only. All 32 slot IDs must be checked
        // before publication, including unused slots on a short service.
        for (uint32_t i=0;i<slots;++i) {
            int32_t id;
            std::memcpy(&id,p+i*sizeof(id),sizeof(id));
            if (id<0 || (id && !supported)) return false;
            sum^=contribution(i,id);
        }
        if (sum!=expected) return false;
        if (result) {
            std::memcpy(result->stopped,p,sizeof(stopped));
            result->digest=sum;
        }
        return true;
    }
};
}
