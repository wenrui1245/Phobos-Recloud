// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#include <map>

namespace PhobosScale {
struct Hit {
    double factor=1.,minimum=.25;
    int duration=0,transition=15;
    double above=0.,below=1.;
    bool invoker=false,reverse=false,ignore=true;
    int ranks=7;
    bool neutral=true,harmless=true;
    bool verses=true,air=true,ground=true,allies=true,owner=true,enemies=true;
};
struct State {
    double prior=1.,target=1.,base=1.,product=1.;
    int32_t start{},duration{},transition{},expiry{};
    int32_t effectStart{},effectFrames{},activeFrames{};
    int32_t type{};
    double weaponAt(int frame) const;
    double effectAt(int frame) const;
    bool expired(int frame) const;
    bool valid() const;
};
class Runtime {
    struct Entry {YR_TechnoRefV1 actor;State state;};
    struct Saved {YR_SavedActorV1 actor;State state;};
    static_assert(sizeof(Saved)==72);
    static constexpr uint32_t capacity=4096;
    std::map<int,Entry> active;
    uint64_t digest{};
    static uint64_t hash(const Entry& entry);
    void put(const Entry& entry);
    const State* find(const YR_TechnoRefV1& actor,int type) const;
public:
    static constexpr uint32_t bytes=8+capacity*sizeof(Saved);
    void hit(const YR_TechnoRefV1&,int type,int tick,const Hit&);
    void layers(const YR_TechnoRefV1&,int type,int tick,double product,int transition);
    int scale(const YR_TechnoRefV1&,int type,int tick) const;
    void retire(int id);
    void invalidate(const YR_TechnoRefV1&,int type,int tick);
    void advance(int id,int type,int tick);
    void clear() {active.clear();digest=0;}
    uint64_t word() const {return digest;}
    bool save(uint8_t* data,const YR_ModulesV1& modules) const;
    static bool read(const uint8_t* data,Runtime* restore=nullptr,YR_RebindActorV1 bind=nullptr) noexcept;
};
}
