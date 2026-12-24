// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_ini.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <utility>

namespace PhobosTasks {
using Id=uint64_t;
enum class Mode { Legacy, Observe, Assisted };
struct Settings {
    Mode mode{Mode::Legacy};
    bool trace{},diagnostics{},arbitrate{};
    int scan{12},interval{8},probe{8},candidates{12},submits{2},factories{4};
    int reserve{2000},ageStep{300},ageLimit{200};
    bool arbitration() const noexcept {return mode==Mode::Assisted && arbitrate;}
    static Settings Read(const YR_SidebarConfigV2& c) noexcept {
        using namespace YRpp::Ini;
        Settings s;
        auto read=[&](const char* key,auto parse) {
            YRpp::Ini::Read<80>(c,"AI",key,YR_INI_RULES,YR_INI_MAP,parse);
        };
        read("AI.System.Mode",[&](auto text) {
            s.mode=Mode::Legacy;
            if (text.size()==7 && !_strnicmp(text.data(),"Observe",7)) s.mode=Mode::Observe;
            if (text.size()==8 && !_strnicmp(text.data(),"Assisted",8)) s.mode=Mode::Assisted;
            return true;
        });
        auto flag=[&](const char* key,bool& field) {
            read(key,[&](auto text) {
                uint32_t v{};
                if (!Boolean(text,v)) return false;
                field=v!=0;return true;
            });
        };
        auto number=[&](const char* key,int& field,int lo,int hi) {
            read(key,[&](auto text) {
                int32_t v{};
                if (!Integer(text,v)) return false;
                field=v<lo ? lo : v>hi ? hi : v;
                return true;
            });
        };
        flag("AI.GarrisonDefense.Diagnostics",s.trace);
        flag("AI.System.Diagnostics",s.diagnostics);
        flag("AI.System.Arbitration",s.arbitrate);
        number("AI.System.ScanBudget",s.scan,3,256);
        number("AI.System.Interval",s.interval,1,300);
        number("AI.System.Arbitration.Interval",s.probe,1,300);
        number("AI.System.Arbitration.CandidateBudget",s.candidates,3,96);
        number("AI.System.Arbitration.SubmitBudget",s.submits,1,8);
        number("AI.System.Arbitration.FactoryBudget",s.factories,1,32);
        number("AI.System.ReserveMoney",s.reserve,0,1000000);
        number("AI.System.Arbitration.AgeStep",s.ageStep,1,18000);
        number("AI.System.Arbitration.AgeLimit",s.ageLimit,0,1000);
        return s;
    }
};

// The consumer advances one indexed factory, team or known task at a
// time. Callbacks must recheck availability after retirement. No world scan.
struct Slice {
    int last{-1},remaining{};
    unsigned lane{};
    std::array<unsigned,3> pending{};
    bool start(const Settings& s,int frame,std::array<unsigned,3> counts) noexcept {
        if (s.mode==Mode::Legacy || frame<0 || frame==last || s.interval<1 || frame%s.interval)
            return false;
        pending=counts;last=frame;remaining=s.scan;
        return true;
    }
    int take() noexcept {
        if (remaining<=0) return -1;
        // At most two empty lanes can precede a nonempty one.
        const unsigned second=(lane+1)%3,third=(lane+2)%3;
        const unsigned n=pending[lane] ? lane : pending[second] ? second : third;
        if (!pending[n]) return -1;
        --pending[n];--remaining;lane=(n+1)%3;
        return int(n);
    }
};

// Store only copied numeric facts. No commands, clock reads, allocations,
// logging, or callbacks during invalidation. Diagnostics never own a task.
struct Trace {
    struct Event {
        Id reservation,sequence;
        int32_t house,unit,building,snapshot,frame,stage,reason,result;
        bool known;
    };
    std::array<Event,192> events{};
    std::array<uint64_t,20> ended{};
    unsigned head{},size{},stages{},ends{};
    uint64_t dropped{},next{1};
    int last{-1};
    bool push(Event e,bool terminal) noexcept {
        if (unsigned(e.reason)>=ended.size() || !e.reservation) return false;
        if (terminal) ++ended[e.reason];
        auto& used=terminal ? ends:stages;
        if (used>=(terminal ? 128u:256u) || size>=(terminal ? 192u:128u)) {
            ++dropped;return false;
        }
        e.sequence=next++;
        events[(head+size)%events.size()]=e;
        ++size;++used;return true;
    }
    unsigned flush(int frame,Event (&out)[2]) noexcept {
        if (frame<0 || frame==last) return 0;
        last=frame;
        const unsigned count=size>=2 ? 2:size;
        if (count) out[0]=events[head];
        if (count==2) out[1]=events[(head+1)%events.size()];
        head=(head+count)%events.size();size-=count;
        return count;
    }
};

// The owner is a zero-based house slot, validated by the caller.
// Local resource keys are registrations from one live scenario, never save
// IDs. The owner supplies an explicit invalidation on transfer or removal.
enum class Source : unsigned { Production, Team, Expansion, Garrison, Repair };
struct Ledger {
    static constexpr unsigned limit=8192,headroom=256;
    struct Task {
        Source source;
        int owner;
        Id parent,target,unit{},producer{},previous{},next{};
    };
    struct Slots { Id first{};unsigned count{}; };
    explicit Ledger(Mode setting=Mode::Legacy) : mode(setting) {}
    void reset(Mode setting) noexcept {
        units.clear();producers.clear();targets.clear();tasks.clear();next=1;mode=setting;
    }
    unsigned occupancy(Id target) const noexcept {
        const auto it=targets.find(target);
        return it==targets.end() ? 0:it->second.count;
    }
    bool held(Id resource,bool factory) const noexcept {
        return mode==Mode::Assisted && resource && (factory ? producers:units).contains(resource);
    }
    const Task* get(Id id) const noexcept {
        const auto it=tasks.find(id);return it==tasks.end() ? nullptr:&it->second;
    }
    Id begin(Source source,int owner,bool eligible,Id parent=0,Id target=0,int capacity=-1) noexcept {
        const bool managed=source==Source::Expansion || source==Source::Garrison || source==Source::Repair;
        if (!eligible || mode==Mode::Legacy || owner<0 || source>Source::Repair || next==UINT64_MAX ||
            tasks.size()>=(managed ? limit:limit-headroom)) return 0;
        if (parent) {
            const auto* root=get(parent);
            if (!root || root->owner!=owner) return 0;
        }
        if (source==Source::Garrison) {
            if (!target || (mode==Mode::Assisted && capacity>=0 && occupancy(target)>=unsigned(capacity))) return 0;
        } else if (target) return 0;
        try {
            auto& task=tasks.emplace(next,Task{source,owner,parent,target}).first->second;
            if (target) {
                auto& slots=targets[target];
                task.next=slots.first;
                if (slots.first) tasks.find(slots.first)->second.previous=next;
                slots.first=next;++slots.count;
            }
            return next++;
        } catch (...) {tasks.erase(next);return 0;}
    }
    // Preflight both resources. If the second insertion fails, undo only the
    // new first claim; an existing producer and its expansion remain intact.
    bool reserve(Id id,int owner,Id actor,Id factory) noexcept {
        auto it=tasks.find(id);
        if (it==tasks.end() || it->second.owner!=owner) return false;
        if (mode!=Mode::Assisted) return true;
        if (it->second.source==Source::Production || it->second.source==Source::Team) return false;
        auto& t=it->second;
        const bool addActor=actor && actor!=t.unit,addFactory=factory && factory!=t.producer;
        if ((addActor && units.contains(actor)) || (addFactory && producers.contains(factory))) return false;
        try {
            if (addActor) units.emplace(actor,id);
            if (addFactory) producers.emplace(factory,id);
        } catch (...) { if (addActor) units.erase(actor);return false; }
        if (t.unit && t.unit!=actor) units.erase(t.unit);
        if (t.producer && t.producer!=factory) producers.erase(t.producer);
        t.unit=actor;t.producer=factory;
        return true;
    }
    void finish(Id id) noexcept {
        auto it=tasks.find(id);
        if (it==tasks.end()) return;
        const auto& t=it->second;
        if (t.unit) units.erase(t.unit);
        if (t.producer) producers.erase(t.producer);
        if (t.target) {
            auto at=targets.find(t.target);
            if (t.previous) tasks.find(t.previous)->second.next=t.next;
            else at->second.first=t.next;
            if (t.next) tasks.find(t.next)->second.previous=t.previous;
            if (!--at->second.count) targets.erase(at);
        }
        tasks.erase(it);
    }
    void invalidate(Id key) noexcept {
        if (!key) return;
        const auto u=units.find(key);
        if (u!=units.end()) finish(u->second);
        const auto f=producers.find(key);
        if (f!=producers.end()) finish(f->second);
        // A destroyed garrison must release every reservation for this
        // building. Follow only its reverse chain, never unrelated tasks.
        const auto it=targets.find(key);
        Id id=it==targets.end() ? 0:it->second.first;
        while (id) {
            const auto following=tasks.find(id)->second.next;
            finish(id);id=following;
        }
    }
private:
    Mode mode;
    Id next{1};
    std::unordered_map<Id,Task> tasks;
    std::unordered_map<Id,Id> units,producers;
    std::unordered_map<Id,Slots> targets;
};

// Caller supplies a valid live producer's per-registration cooldown after
// checking native work, ownership, rotation and protected harvesters.
struct Quota {
    int frame{-1},offers{},commits{};
    bool sampled{};
    bool enter(const Settings& s,int now) noexcept {
        if (!s.arbitration() || now<0 || now<frame) return false;
        if (frame!=now) {frame=now;offers=commits=0;sampled=false;}
        return true;
    }
    int factories(const Settings& s,int now,int available) noexcept {
        if (!enter(s,now) || sampled || available<0) return 0;
        sampled=true;
        return available<s.factories ? available:s.factories;
    }
    bool probe(const Settings& s,int now,int64_t& next) noexcept {
        if (!enter(s,now) || now<next || offers+3>s.candidates) return false;
        next=int64_t(now)+s.probe;
        offers+=3;return true;
    }
    // Reserve before dispatch so a nested callback cannot oversubscribe.
    // Release on a failed commit, never on mere product retirement.
    bool claim(const Settings& s,int now) noexcept {
        if (!enter(s,now) || commits>=s.submits || commits>=offers/3) return false;
        ++commits;return true;
    }
    void rejected(int now) noexcept {
        if (frame==now && commits>0) --commits;
    }
};

struct Wallet {int32_t money;int64_t unpaid,promised;bool fragile;};
struct Offer {
    Source source;
    bool recovery,airDefense,attacked;
    int cost,startup,age;
    int64_t credit; // existing promise for this task only
};
struct Winner {
    int score{-1},age{};
    Source source{};
    bool consider(const Settings& s,const Wallet& w,const Offer& o) noexcept {
        if (!s.arbitration() || s.ageStep<1 || o.age<0 || w.unpaid<0 || w.promised<0 ||
            o.startup<0 || o.credit<0 || o.credit>w.promised ||
            (o.recovery && o.source!=Source::Expansion)) return false;
        const int base=o.source==Source::Expansion ? (o.recovery ? 750:200) :
            o.source==Source::Garrison ? (o.airDefense ? 600:400)+(o.attacked ? 100:0) :
            o.source==Source::Repair ? 500:-1;
        if (base<0) return false;
        const int64_t need=int64_t(o.cost>0 ? o.cost:0)+o.startup;
        const int64_t floor=o.recovery ? 0:int64_t(s.reserve)*(w.fragile ? 2:1);
        // Subtract nonnegative obligations one at a time to avoid signed
        // overflow even on malformed totals. A free request spends nothing.
        if (need) {
            const int64_t left=int64_t(w.money)-need-floor;
            if (left<w.unpaid || left-w.unpaid<w.promised-o.credit) return false;
        }
        const int64_t bonus=50LL*o.age/s.ageStep;
        const int rank=base+(bonus>s.ageLimit ? s.ageLimit:int(bonus));
        if (rank<score || (rank==score && (o.age<age || (o.age==age && o.source>=source))))
            return false;
        score=rank;age=o.age;source=o.source;return true;
    }
};
}
