// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "passenger_rules.h"
#include "economic_visual_api.h"
#include <map>
#include <unordered_map>
#include <vector>

namespace PhobosCargo {
class Runtime {
    struct Entry {
        YR_TechnoRefV1 actor;
        int type;
        Timer timer;
        int last=-1;
    };
    struct Record { YR_SavedActorV1 ref;int32_t type,remaining; };
    static_assert(sizeof(Record)==16);
    static constexpr uint32_t limit=4096;
    // Ordered live timers -> canonical save without a sorting scratch copy.
    std::map<int,Entry> live;
    std::vector<int> due;
    std::vector<YR_SeatInfoV1> seats;
    struct Label {YR_TechnoRefV1 ref;int owner,type,tick,cash;unsigned houses;};
    std::unordered_map<int,Label> labels; // local only; excluded from persistence and Word
    uint64_t word{};
    bool draining{};
    static uint64_t Key(int kind,int type) {return uint64_t(type)*4+kind;}
    static uint64_t Hash(const Entry&) noexcept;
    bool ReadSeats(const YR_TechnoRefV1&,uint32_t count);
    void Store(const Entry&);
public:
    static constexpr uint32_t bytes=8+sizeof(Record)*limit;
    const YR_ModulesV1* modules{};
    const YR_ActionsV1* actions{};
    std::unordered_map<uint64_t,Policy> rules;
    void Retire(int id,bool retired=false) noexcept;
    void Tick(const YR_TechnoRefV1&,int type,int frame,int count,bool inhibited);
    void Commit(uint64_t token,int frame);
    void Draw(const YR_BEventV1&,const YR_TechnoReaderV1*);
    void Clear() noexcept;
    uint64_t Word() const noexcept {return word;}
    int Save(uint8_t*,uint32_t) const noexcept;
    static int Validate(const uint8_t*,uint32_t) noexcept;
    int Restore(const uint8_t*,uint32_t,YR_RebindActorV1) noexcept;
};
}
