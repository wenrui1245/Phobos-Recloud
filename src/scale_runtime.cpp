// SPDX-License-Identifier: GPL-3.0-or-later
#include "scale_runtime.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <climits>
#include <limits>

namespace PhobosScale {
namespace {
constexpr uint32_t format=0x314c4353;
double blend(double from,double to,int64_t elapsed,int frames) {
    if (frames<=0 || elapsed>=frames) return to;
    if (elapsed<=0) return from;
    const double t=double(elapsed)/frames;
    return from+(to-from)*(t*t*(3.-2.*t));
}
bool supported(const YR_TechnoRefV1& a) {
    return a.id>0 && a.registration && a.generation &&
        (a.kind==YR_TECHNO_UNIT || a.kind==YR_TECHNO_AIRCRAFT);
}
}
double State::weaponAt(int tick) const {
    if (!duration) return 1.;
    const auto at=(std::min)(tick,expiry);
    const double value=blend(prior,target,int64_t(at)-start,transition);
    return tick<expiry ? value : blend(value,1.,int64_t(tick)-expiry,transition);
}
double State::effectAt(int tick) const {
    return blend(base,product,int64_t(tick)-effectStart,effectFrames);
}
bool State::expired(int tick) const {
    return (!duration || int64_t(tick)>=int64_t(expiry)+transition) &&
        product==1. && !activeFrames && int64_t(tick)>=int64_t(effectStart)+effectFrames;
}
bool State::valid() const {
    const auto finite=[](double v){return v>0. && v<=(std::numeric_limits<float>::max)();};
    return type>=0 && finite(prior) && prior<=1. && finite(target) && target<=1. &&
        finite(base) && finite(product) && start>=0 && duration>=0 && transition>=0 &&
        expiry>=start && (duration ? expiry>=duration : !expiry && !start && prior==1. && target==1.) &&
        effectStart>=0 && effectFrames>=0 && activeFrames>=0;
}
uint64_t Runtime::hash(const Entry& e) {
    const auto& s=e.state;
    uint64_t h=(uint64_t(e.actor.id)<<32)|uint32_t(e.actor.kind);
    const auto mix=[&](uint64_t v){h=(h^v)*0x9e3779b185ebca87ull;h^=h>>31;};
    mix(std::bit_cast<uint64_t>(s.prior));mix(std::bit_cast<uint64_t>(s.target));
    mix(std::bit_cast<uint64_t>(s.base));mix(std::bit_cast<uint64_t>(s.product));
    mix(s.start);mix(s.duration);mix(s.transition);mix(s.expiry);
    mix(s.effectStart);mix(s.effectFrames);mix(s.activeFrames);mix(s.type);
    return h;
}
void Runtime::put(const Entry& e) {
    if (!supported(e.actor) || !e.state.valid()) return;
    if (active.size()>=capacity && !active.contains(e.actor.id)) return;
    auto [it,inserted]=active.try_emplace(e.actor.id,e);
    if (!inserted) {digest^=hash(it->second);it->second=e;}
    digest^=hash(e);
}
const State* Runtime::find(const YR_TechnoRefV1& a,int type) const {
    const auto it=active.find(a.id);
    if (it==active.end()) return nullptr;
    const auto& e=it->second;
    return e.actor.registration==a.registration && e.actor.generation==a.generation &&
        e.actor.kind==a.kind && e.state.type==type ? &e.state : nullptr;
}
// Mix Misc/VoxelScale.cpp. During the hold period stack against the
// destination, not the interpolated size. Recovery starts at exact expiry.
void Runtime::hit(const YR_TechnoRefV1& a,int type,int tick,const Hit& h) {
    if (tick<0 || h.duration<=0 || h.duration>INT_MAX-tick || h.transition<0 ||
        !(h.factor>0. && h.factor<1. && h.minimum>0. && h.minimum<=1.)) return;
    const auto* previous=find(a,type);
    State s=previous ? *previous : State{};
    s.type=type;
    const double displayed=s.weaponAt(tick);
    const bool stacking=s.duration && tick<s.expiry;
    const double before=stacking ? s.target : displayed;
    const double after=(std::min)(before,(std::max)(h.minimum,before*h.factor));
    if (after!=s.target || !stacking || s.transition!=h.transition) {
        s.prior=displayed;s.start=tick;s.transition=h.transition;
    }
    s.target=after;s.duration=h.duration;s.expiry=tick+h.duration;
    put({a,s});
}
void Runtime::layers(const YR_TechnoRefV1& a,int type,int tick,double product,int frames) {
    if (tick<0 || frames<0 || !(product>0.) || !std::isfinite(product)) return;
    const auto* previous=find(a,type);
    if (!previous && product==1. && !frames) return;
    State s=previous ? *previous : State{};
    s.type=type;
    if (product!=s.product) {
        s.base=s.effectAt(tick);s.product=product;s.effectStart=tick;
        s.effectFrames=(std::max)(frames,s.activeFrames);
    }
    s.activeFrames=frames;
    if (s.expired(tick)) retire(a.id);
    else put({a,s});
}
int Runtime::scale(const YR_TechnoRefV1& a,int type,int tick) const {
    const auto* s=find(a,type);
    if (!s || tick<0) return 1000;
    const auto value=1000.*s->weaponAt(tick)*s->effectAt(tick);
    return int(std::clamp(value,1.,8000.)+.5);
}
void Runtime::invalidate(const YR_TechnoRefV1& a,int type,int tick) {
    if (const auto* entry=find(a,type)) {
        State s=*entry;
        s.base=s.product=1.;
        s.effectStart=s.effectFrames=s.activeFrames=0;
        if (s.expired(tick)) retire(a.id);
        else put({a,s});
    }
}
void Runtime::retire(int id) {
    const auto it=active.find(id);
    if (it!=active.end()) {digest^=hash(it->second);active.erase(it);}
}
void Runtime::advance(int id,int type,int tick) {
    if (active.empty()) return;
    const auto it=active.find(id);
    if (it!=active.end() && (it->second.state.type!=type || it->second.state.expired(tick))) retire(id);
}
bool Runtime::save(uint8_t* data,const YR_ModulesV1& modules) const {
    if (!modules.persist) return false;
    std::memset(data,0,bytes);
    const uint32_t count=uint32_t(active.size());
    std::memcpy(data,&format,4);std::memcpy(data+4,&count,4);data+=8;
    // Live rows only, in stable order. Each handle is translated exactly once.
    for (const auto& [id,e]:active) {
        Saved row{{},e.state};
        if (modules.persist(&e.actor,&row.actor)!=1 || row.actor.id!=id || row.actor.kind!=e.actor.kind) return false;
        std::memcpy(data,&row,sizeof(row));data+=sizeof(row);
    }
    return true;
}
bool Runtime::read(const uint8_t* data,Runtime* out,YR_RebindActorV1 bind) noexcept try {
    const auto end=data+bytes;
    uint32_t version,count;
    std::memcpy(&version,data,4);std::memcpy(&count,data+4,4);data+=8;
    if (version!=format || count>capacity) return false;
    uint64_t generation=0;
    int last=0;
    // Validate saved rows before publishing any of them. The caller clears
    // all segments on any failed bind, including failures in later rows.
    for (uint32_t i=0;i<count;++i) {
        Saved row;
        std::memcpy(&row,data,sizeof(row));data+=sizeof(row);
        if (row.actor.id<=last || (row.actor.kind!=YR_TECHNO_UNIT && row.actor.kind!=YR_TECHNO_AIRCRAFT) ||
            !row.state.valid()) return false;
        last=row.actor.id;
        if (out) {
            Entry e{{},row.state};
            if (!bind || bind(row.actor,&e.actor)!=1 || e.actor.id!=last ||
                e.actor.kind!=row.actor.kind || !supported(e.actor)) return false;
            if (generation && e.actor.generation!=generation) return false;
            generation=e.actor.generation;
            out->put(e);
        }
    }
    while (data<end) if (*data++) return false;
    return true;
} catch (...) {return false;}
}
