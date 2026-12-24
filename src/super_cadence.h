// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_refs_api.h"
#include "yrpp_b_api.h"
#include <bit>
#include <cstring>

namespace PhobosSimulation {
// Mix House/Hooks.cpp:598-624. The timer starts before the campaign IQ
// check. Only the host may run the original evaluation and draw its RNG.
struct SuperCadence {
    struct Timer {YR_WorldHouseV1 house; uint32_t start;};
    struct Row {YR_SavedHouseV1 house; uint32_t start;};
    struct Block {uint32_t tag,mask; Row rows[32];};
    static_assert(sizeof(Block)==392);
    static constexpr uint32_t bytes=sizeof(Block),magic=0x31444353;
    uint64_t handle{},digest{};
    const YR_ReferencesV1* refs{};
    int delay{};
    bool bound{},enabled{};
    uint32_t mask{};
    Timer timers[32]{};

    static uint64_t stamp(const Timer& t) noexcept {
        uint64_t x=uint64_t(uint32_t(t.house.id))<<32 | t.start;
        x^=(uint64_t(t.house.slot)+1)*0x9e3779b185ebca87ull;
        x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;
        return x^(x>>27);
    }
    void clear() noexcept {mask=0;digest=0;}
    void put(const Timer& t) noexcept {
        const unsigned slot=t.house.slot;
        const auto bit=1u<<slot;
        if (mask&bit) digest^=stamp(timers[slot]);
        timers[slot]=t;
        mask|=bit;
        digest^=stamp(t);
    }
    bool due(const YR_BEventV1& e) noexcept {
        if (delay<=0) return true;
        const auto& h=e.owner;
        const auto& prev=timers[h.slot];
        if ((mask&(1u<<h.slot)) && prev.house.id==h.id && prev.house.generation==h.generation &&
            uint32_t(e.tick)-prev.start<uint32_t(delay)) return false;
        put({{h.generation,h.slot,h.id},uint32_t(e.tick)});
        return true;
    }
    bool save(uint8_t* dest) const noexcept {
        Block b{magic,mask};
        if (mask && (!refs || !refs->save_house || !handle)) return false;
        // Only occupied slots on save. The fixed image has canonical zero holes.
        for (auto bits=mask;bits;bits&=bits-1) {
            const int i=std::countr_zero(bits);
            auto& row=b.rows[i];
            if (refs->save_house(timers[i].house,&row.house)!=1 ||
                row.house.slot!=i || row.house.id!=timers[i].house.id) return false;
            row.start=timers[i].start;
        }
        std::memcpy(dest,&b,bytes);
        return true;
    }
    static bool read(const uint8_t* src,SuperCadence* into=nullptr) noexcept {
        Block b{};
        std::memcpy(&b,src,bytes);
        if (b.tag!=magic || (into && b.mask &&
            (!into->handle || !into->refs || !into->refs->bind_house))) return false;
        // Every fixed slot must be validated, including padding for absent houses.
        for (int i=0;i<32;++i) {
            const auto& r=b.rows[i];
            if (!(b.mask&(1u<<i))) {
                if (r.house.slot || r.house.id || r.start) return false;
                continue;
            }
            if (r.house.slot!=i || r.house.id<0) return false;
            if (into) {
                Timer t{};
                if (into->refs->bind_house(&r.house,&t.house)!=1 || !t.house.generation ||
                    t.house.id!=r.house.id || t.house.slot!=i) return false;
                t.start=r.start;
                into->put(t);
            }
        }
        return true;
    }
};
}
