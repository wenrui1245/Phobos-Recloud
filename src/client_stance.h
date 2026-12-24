// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <cstddef>
#include <unordered_set>

namespace PhobosClient {
// Shared selection intent. Feed eligible live subjects from one authorized
// batch only. A mixed group turns on, only an all-on group turns off.
// A bare submit_selection callback has no batch boundary or initial state.
struct Stance {
    enum Mode : uint8_t { Aggressive=1, CeaseFire=2 };
    struct Selection {
        bool any{},all=true;
        void observe(bool eligible,bool on) noexcept {
            if (eligible) {any=true;all&=on;}
        }
        int desired() const noexcept {return any ? int(!all) : -1;}
    };
    static bool eligible(bool enabled,int explicitSwitch,bool armed,bool openTopped,
                         bool specialist,bool empCannon,bool live,bool berserk,bool owned) noexcept {
        if (!enabled || !live || berserk || !owned) return false;
        return explicitSwitch<0 ? (armed || openTopped) && !specialist && !empCannon : explicitSwitch==1;
    }
    static uint8_t change(uint8_t active,uint8_t editable,Mode mode,int desired) noexcept {
        if (unsigned(desired)>1 || !(editable&mode)) return active;
        if (!desired) return active&~mode;
        const auto other=mode==CeaseFire ? Aggressive : CeaseFire;
        return uint8_t((active|mode)&~(editable&other));
    }

    // Type defaults are independent of the General hotkey switches.
    // Store only explicit cease-fire types. P05 owns the earlier structure
    // decision, attack-move, exemption and per-weapon policy.
    uint64_t handle{};
    std::unordered_set<uint64_t> defaults;
    static uint64_t index(int kind,int type) noexcept {return uint64_t(type)*4+kind;}
    void bind(int kind,int type,bool on) {
        const auto k=index(kind,type);
        if (on) defaults.insert(k);
        else defaults.erase(k);
    }
    int32_t decide(const YR_BEventV1& e,YR_BReplyV1& out,
                   const YR_TechnoReaderV1* reader,const YR_BOperationsV1* ops) const noexcept {
        if (!handle || defaults.empty() || e.stage!=YR_B_STANCE ||
            (e.kind!=YR_B_STANCE_SCAN && e.kind!=YR_B_STANCE_RETALIATE) ||
            e.original!=1 || e.current!=1 || !e.actor.generation || !e.actor.registration ||
            e.actor.id<=0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
            e.owner.generation!=e.actor.generation || e.owner.id<=0 || unsigned(e.owner.slot)>=32 ||
            !reader || !reader->read) return YR_B_PASS;
        YR_TechnoSnapshotV1 type{};
        if (reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&type)!=YR_TECHNO_OK ||
            type.strength<=0 || type.owner_id!=e.owner.id || type.type_index<0 ||
            !defaults.contains(index(e.actor.kind,type.type_index))) return YR_B_PASS;
        if (e.actor.kind!=YR_TECHNO_BUILDING) {
            // Never infer a carrier's stance from its passenger, or use
            // the offline-only read_link service in a simulation decision.
            if (!ops || ops->struct_size<offsetof(YR_BOperationsV1,actor)+sizeof(ops->actor) ||
                !ops->actor) return YR_B_PASS;
            YR_BActorStateV1 state{};
            auto& b=state.launcher.base;
            b.struct_size=sizeof(state);
            if (ops->actor(&e.actor,-1,&b)!=1 || b.struct_size<sizeof(state) ||
                state.active!=1 || state.transported || state.limbo ||
                b.owner.id!=e.owner.id || b.owner.generation!=e.owner.generation ||
                b.owner.slot!=e.owner.slot) return YR_B_PASS;
        }
        out.value=0;
        return YR_B_SET;
    }
};
}
