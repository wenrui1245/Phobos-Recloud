// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "passenger_rules.h"
#include <cstddef>
#include <unordered_set>

namespace PhobosAI {
// X093. Mask bits are native slots, never compacted. The host samples once
// in original order, including self if selected by the configured category.
struct Succession {
    unsigned houses{};
    std::unordered_set<uint64_t> excluded;
    void clear() noexcept {houses=0;excluded.clear();}
    void configure(const PhobosRules::Rules& general) {
        houses=0;
        PhobosCargo::Houses(general,"ReorganizeToWhenDefeated",houses);
    }
    void bind(const PhobosRules::Rules& type,int kind,int index) {
        if (!(houses&7)) return;
        const uint64_t key=uint64_t(index)*4+kind;
        excluded.erase(key);
        if (type.flag("ReorganizeToWhenDefeated.Excluded",0)) excluded.insert(key);
    }
    // Valid excludes passive, observer and defeated houses. Team means
    // owner plus allies. No draw with an empty mask, even for self-only.
    static uint32_t candidates(unsigned relation,int self,uint32_t valid,
        uint32_t human,uint32_t allies) noexcept {
        if (unsigned(self)>=32) return 0;
        const auto own=uint32_t(1)<<self;
        const auto permitted=((relation&1) ? own:0) |
            ((relation&2) ? allies&~own:0) | ((relation&4) ? ~(allies|own):0);
        const uint32_t choices=valid&permitted;
        return (human&choices) ? human&choices:choices;
    }
    bool deny(const YR_BEventV1& e,const YR_TechnoReaderV1* reader) const noexcept {
        if (excluded.empty() || e.original!=1 || e.current!=1 || unsigned(e.instance)>=32 ||
            e.instance==e.owner.slot || unsigned(e.owner.slot)>=32 || e.owner.id<=0 ||
            !e.owner.generation || e.actor.generation!=e.owner.generation || !e.actor.registration ||
            e.actor.id<=0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING || e.type_index<0) return false;
        if (!excluded.contains(uint64_t(e.type_index)*4+e.actor.kind)) return false;
        // Legacy providers expose only the synchronous policy event. Preserve
        // their exclusion. A live reader must confirm this exact registration.
        if (!reader || reader->struct_size<offsetof(YR_TechnoReaderV1,read)+sizeof(reader->read) ||
            !reader->read) return true;
        YR_TechnoSnapshotV1 live{};
        return reader->read(&e.actor,e.type_index,&live)==YR_TECHNO_OK &&
            live.type_index==e.type_index && live.owner_id==e.owner.id && live.strength>0 &&
            !(live.flags&YR_TECHNO_IN_LIMBO);
    }
};
}
