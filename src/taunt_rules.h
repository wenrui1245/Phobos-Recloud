// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <utility>

namespace PhobosTaunt {
struct Less {
    using is_transparent=void;
    bool operator()(const std::string& a,const std::string& b) const {return _stricmp(a.c_str(),b.c_str())<0;}
    bool operator()(const std::string& a,const char* b) const {return _stricmp(a.c_str(),b)<0;}
    bool operator()(const char* a,const std::string& b) const {return _stricmp(a,b.c_str())<0;}
};
struct Rule {
    std::string warhead;
    std::set<std::string,Less> required;
    int delay=30;
    template<class Reader,class Known>
    bool bind(const Reader& ini,Known known) {
        warhead=ini.text("Taunt.Warhead");
        required.clear();
        if (warhead.empty() || warhead.size()>=128 || !_stricmp(warhead.c_str(),"none") ||
            !_stricmp(warhead.c_str(),"<none>")) return false;
        delay=(std::max)(1,ini.integer("Taunt.Delay",30));
        // Only at registry bind, after forward references are available.
        for (const auto& id:ini.list("Taunt.RequiredAttachEffects"))
            if (known(id.c_str())) required.emplace(id);
        return !required.empty();
    }
    bool matches(const char* id) const {return id && required.contains(id);}
};
// Mix AttachEffectClass.cpp 229-295,1818-1821. The source cursor is
// derived and resets on load. Per-layer progress and timers are not.
struct Progress {
    uint32_t cursor{},remaining{};
    int64_t ready{};
};
struct Source {
    uint64_t id{};
    int carrier{};
    bool available{},enabled{};
    Progress progress{};
    const Rule* rule{};
};
struct Marker {int recipient{};bool available{};const char* type{};};
struct Round {
    uint32_t source{};
    int last=-1;
    void reset() {source=0;last=-1;}
    template<class View>
    void update(int tick,View& view) {
        if (tick<0 || tick==last) return;
        last=tick;
        const uint32_t sources=view.sources(),total=view.layers();
        if (!sources) {source=0;return;}
        if (!total) return;
        // At most 64 source probes. Unavailable and disabled emitters
        // still occupy their original slots, including waiting layers.
        const auto limit=(std::min)(sources,64u);
        for (uint32_t i=0;i<limit;++i) {
            source%=sources;
            const auto actor=view.emitter(source++);
            if (!actor.id || !actor.rule) return;
            auto p=actor.progress;
            if (!actor.available) {
                p.remaining=0;
                view.store(actor.id,p);
                if (!view.release(actor.id)) return;
                continue;
            }
            if (p.ready>tick || !actor.enabled) continue;
            if (!p.remaining) {p.remaining=total;p.cursor=0;}
            // The budget counts all layers, including unrelated ones.
            // Do not reorder by recipient or scan a fresh roster per source.
            const auto count=(std::min)({total,p.remaining,128u});
            for (uint32_t j=0;j<count;++j) {
                p.cursor%=total;
                const auto mark=view.marker(p.cursor++);
                --p.remaining;
                if (!mark.available || mark.recipient==actor.carrier || !actor.rule->matches(mark.type)) continue;
                // Adapter applies house/armor/invulnerability and validates
                // both refs after synchronous writes. False invalidates view.
                if (!view.consider(actor.id,mark.recipient)) return;
            }
            if (!p.remaining) p.ready=int64_t(tick)+actor.rule->delay;
            view.store(actor.id,p);
            return;
        }
    }
};
}
