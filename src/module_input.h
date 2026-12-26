// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_sync_api.h"
#include "yrpp_services.hpp"

namespace PhobosSimulation {
// Private Phobos module IDs. Never copy the old EventExt layout, house,
// frame or target bytes. Only commands with a live executor get a wire bit.
struct ModuleInput {
    enum Command : uint32_t {
        None=0, Approach=1, AutoRepair=2, ManualReload=3, Aggressive=4,
        CeaseFire=5, Reversing=6, SecondRally=7
    };
    static constexpr uint32_t Bit(uint32_t id) noexcept {
        return id>=AutoRepair && id<=Reversing ? 1u<<(id-1) : 0;
    }
    using Key=Command (*)(void*,const YR_SyncInputV1&) noexcept;
    using Execute=void (*)(void*,uint64_t,Command,const YR_SyncNoticeV1&) noexcept;
    struct Routes { uint32_t enabled; Key key; Execute execute; };

    const YR_ModuleSyncV1* api{};
    Routes routes{};
    int32_t (*stanceSelection)(int32_t){};

    void bind(const YR_ServicesV1* registry,const YR_ModuleSyncV1& base,Routes wanted) noexcept {
        *this={};
        if (!wanted.enabled || !wanted.key || !wanted.execute ||
            base.struct_size<offsetof(YR_ModuleSyncV1,submit) || !base.enable) return;
        constexpr auto group=Bit(ManualReload)|Bit(Aggressive)|Bit(CeaseFire)|Bit(Reversing);
        constexpr uint32_t prefix=offsetof(YR_ModuleSyncV1,submit_selection);
        const bool selection=(wanted.enabled&group)!=0 && base.struct_size>=sizeof(base) &&
            YRpp::FindV1<YR_ModuleSyncV1>(registry,YR_MODULE_SYNC_SERVICE)==&base && base.submit_selection;
        const bool house=(wanted.enabled&Bit(AutoRepair))!=0 && base.struct_size>=prefix &&
            YRpp::FindV1<YR_ModuleSyncV1>(registry,YR_MODULE_SYNC_SERVICE,prefix)==&base && base.submit;
        wanted.enabled&=(selection ? group:0u)|(house ? Bit(AutoRepair):0u);
        if (wanted.enabled) {api=&base;routes=wanted;}
    }
    // For a local input callback only. The resolver maps a user command,
    // never an individual actor, to a whole-selection operation.
    bool post(void* user,const YR_SyncInputV1* input) const noexcept {
        if (!api || !user || !input || input->struct_size<sizeof(*input) ||
            unsigned(input->house_slot)>=32 || input->house_id<=0 || input->frame<0) return false;
        const auto command=routes.key(user,*input);
        if (!(routes.enabled&Bit(command))) return false;
        if (command==Aggressive || command==CeaseFire) {
            const int32_t desired=stanceSelection ? stanceSelection(command==Aggressive ? 1:2):-1;
            return unsigned(desired)<=1 && api->submit_selection(command,reinterpret_cast<const uint8_t*>(&desired),sizeof(desired))>0;
        }
        return command==AutoRepair ? api->submit(command,nullptr,0)==YR_SIM_QUEUED :
            api->submit_selection(command,nullptr,0)>0;
    }
    // The host validates the sender, increasing wire sequence and current
    // ownership. No secondary sequence cache (it would need persistence).
    bool dispatch(void* user,uint64_t token,const YR_SimNoticeV1* n) const noexcept {
        if (!user || !token || !n || n->struct_size<sizeof(YR_SyncNoticeV1) ||
            !(routes.enabled&Bit(n->event))) return false;
        const bool stance=n->event==Aggressive || n->event==CeaseFire;
        if (stance ? n->size!=sizeof(int32_t) || !n->data : n->size!=0) return false;
        const auto& wire=*reinterpret_cast<const YR_SyncNoticeV1*>(n);
        if (unsigned(wire.source_slot)>=32 || wire.source_id<=0 || !wire.sequence ||
            wire.accepted_frame<0 || wire.accepted_frame>n->frame) return false;
        const auto& target=wire.selected;
        if (n->event==AutoRepair) {
            if (target.generation || target.registration || target.id || target.kind) return false;
        } else if (!target.generation || !target.registration || target.id<=0 ||
                   unsigned(target.kind)>YR_TECHNO_BUILDING) return false;
        routes.execute(user,token,Command(n->event),wire);
        return true;
    }
};
}
