// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "stance_api.h"
#include "type_values.h"
#include <unordered_map>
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
    const YR_StanceV1* api{};
    struct Rule {int aggressive{},cease{},defaults{};};
    std::unordered_map<uint64_t,Rule> rules;
    void configure(const PhobosRules::Rules& c,const PhobosRules::Rules& general,int kind,int type) {
        Rule r;
        const auto enabled=[&](const char* global,const char* tag) {
            if (!general.flag(global,0)) return 0;
            const int value=c.flag(tag,-1);return value<0 ? 1:value ? 2:0;
        };
        r.aggressive=enabled("EnableAggressiveStance","AggressiveStance.Togglable");
        r.cease=enabled("EnableCeaseFireStance","CeaseFireStance.Togglable");
        r.defaults=(c.flag("AggressiveStance",0) ? 1:0)|(c.flag("CeaseFireStance",0) ? 2:0);
        rules.insert_or_assign(index(kind,type),r);
    }
    std::unordered_set<uint64_t> defaults;
    static uint64_t index(int kind,int type) noexcept {return uint64_t(type)*4+kind;}
    void bind(int kind,int type,bool on) {
        const auto k=index(kind,type);
        if (on) defaults.insert(k);
        else defaults.erase(k);
    }
    int32_t decide(const YR_BEventV1& e,YR_BReplyV1& out,
                   const YR_TechnoReaderV1* reader,const YR_BOperationsV1* ops) const noexcept {
        if (handle && e.stage==YR_B_STANCE && e.kind>=4 && e.kind<=6) {
            const auto it=rules.find(index(e.actor.kind,e.type_index));
            if (it==rules.end()) return YR_B_PASS;
            out.value=e.kind==4 ? it->second.aggressive:e.kind==5 ? it->second.cease:it->second.defaults;
            return YR_B_SET;
        }
        if (!handle || e.stage!=YR_B_STANCE || (defaults.empty() && (!api || !api->read)) ||
            (e.kind!=YR_B_STANCE_SCAN && e.kind!=YR_B_STANCE_RETALIATE) ||
            e.original!=1 || e.current!=1 || !e.actor.generation || !e.actor.registration ||
            e.actor.id<=0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
            e.owner.generation!=e.actor.generation || e.owner.id<=0 || unsigned(e.owner.slot)>=32 ||
            !reader || !reader->read) return YR_B_PASS;
        YR_TechnoSnapshotV1 type{};
        if (reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&type)!=YR_TECHNO_OK ||
            type.strength<=0 || type.owner_id!=e.owner.id || type.type_index<0) return YR_B_PASS;
        const int state=api && api->read ? api->read(&e.actor):-1;
        const bool cease=state>=0 && (state&8) ? (state&2)!=0 : defaults.contains(index(e.actor.kind,type.type_index));
        if (!cease) return YR_B_PASS;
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
