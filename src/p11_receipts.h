// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "p11_income.h"
#include "p11_digits.h"
#include "local_events_api.h"
#include <vector>

namespace PhobosIncome {
// Offline presentation. Actual deltas arrive after commit; audience is checked
// against the host-authorized visible marker at paint time.
// The local object service is mandatory for transfer-away-and-back,
// temporary removal and restore invalidation even without an intervening draw.
struct Receipts {
    struct Item {int64_t due,amount;};
    static constexpr int Life=75;
    struct Window {
        int type=-1,owner=-1,id=-1,last=-1;
        unsigned head{};
        std::vector<Item> slots;

        void add(int tick,int delay,int value) {
            const int64_t bucket=(int64_t(tick)+delay-1)/delay*delay;
            if (!slots.empty() && slots[head].due==bucket) {
                auto& total=slots[head].amount;
                if ((value>0 && total>INT64_MAX-value) || (value<0 && total<INT64_MIN-value))
                    slots.clear();
                else total+=value;
            } else {
                // At most 76 visible labels plus one pending interval.
                const auto cap=unsigned(Life/delay)+2;
                if (slots.empty()) slots.reserve(cap);
                if (slots.size()<cap) {
                    head=unsigned(slots.size());
                    slots.push_back({bucket,value});
                } else {
                    head=(head+1)%cap;
                    slots[head]={bucket,value};
                }
            }
            last=tick;
        }
    };
    Sites sites;
    std::unordered_map<uint64_t,Window> windows;
    uint64_t generation{};
    bool watching{};

    void reset() noexcept {
        windows.clear();
        generation=0;
    }
    void notice(const YR_LocalNoticeV1* n) noexcept {
        if (!watching) return;
        if (!n || n->struct_size<sizeof(*n)) {reset();return;}
        if (n->channel==YR_NOTICE_SESSION) {
            reset();
            if (n->event==YR_NOTICE_READY || n->event==YR_NOTICE_RESTORED) generation=n->generation;
        } else if (n->channel==YR_NOTICE_OBJECT && generation && n->generation==generation &&
            n->subject.kind==YR_TECHNO_BUILDING && !windows.empty()) {
            windows.erase(n->subject.registration);
        }
    }
    template<class Parse>
    void bind(const PhobosRules::Rules& type,int index,Parse house) noexcept {
        if (sites.enabled.contains(index)) windows.clear();
        sites.bind(type,index,house);
    }
    void settled(const YR_BEventV1& e,const YR_TechnoReaderV1* reader) noexcept {
        if (!watching || !generation || sites.enabled.empty() || e.struct_size<sizeof(e) ||
            e.stage!=YR_B_SETTLED || e.actor.kind!=YR_TECHNO_BUILDING || !e.actor.registration ||
            e.actor.generation!=generation || e.owner.generation!=generation || e.tick<0 ||
            (e.kind!=YR_B_SETTLED_ORE && e.kind!=YR_B_SETTLED_GRIND && e.kind!=YR_B_SETTLED_REPAIR) || !e.original) return;
        const auto key=e.actor.registration;
        int type=-1;
        const auto* style=sites.resolve(e,reader,&type);
        YR_SessionInfoV1 session{};
        YR_OwnerInfoV1 owner{};
        if (!style || !style->audience ||
            reader->struct_size<offsetof(YR_TechnoReaderV1,read_session)+sizeof(reader->read_session) ||
            !reader->read_session || !reader->read_owner ||
            reader->read_session(&session)!=YR_TECHNO_OK || session.generation!=generation ||
            session.local_slot<0 ||
            reader->read_owner(&e.actor,&owner)!=YR_TECHNO_OK || owner.id!=e.owner.id ||
            owner.slot!=e.owner.slot || (owner.flags&YR_OWNER_DEFEATED) ||
            (!style->allowAI && !(owner.flags&YR_OWNER_HUMAN_CONTROL))) {
            windows.erase(key);
            return;
        }
        try {
            auto& w=windows[key];
            if (w.type!=type || w.id!=e.actor.id || w.owner!=owner.id || w.last>e.tick) {
                w.slots.clear();w.type=type;w.owner=owner.id;w.id=e.actor.id;
            }
            w.add(e.tick,style->delay,e.original);
        } catch (...) { windows.erase(key); }
    }
    void draw(const YR_BEventV1& e,const YR_TechnoReaderV1* reader) noexcept {
        if (windows.empty() || e.struct_size<sizeof(e) || e.stage!=YR_B_MARKER ||
            e.kind!=YR_B_MARKER_AFTER || e.actor.kind!=YR_TECHNO_BUILDING ||
            !generation || e.actor.generation!=generation) return;
        const auto it=windows.find(e.actor.registration);
        if (it==windows.end()) return;
        const auto& w=it->second;
        const auto& m=e.data.marker;
        if (e.owner.generation!=generation || e.owner.id!=w.owner || e.actor.id!=w.id || e.tick<w.last ||
            m.strength<=0 ||
            w.slots.empty() || e.tick>w.slots[w.head].due+Life) {
            windows.erase(it);return;
        }
        if (!m.render || !m.render->blend || (w.slots.size()==1 && w.slots[w.head].due>e.tick)) return;
        YR_TechnoSnapshotV1 live{};
        if (!reader || reader->struct_size<offsetof(YR_TechnoReaderV1,read_effect_summary) ||
            !reader->read || reader->read(&e.actor,w.type,&live)!=YR_TECHNO_OK ||
            live.type_index!=w.type || live.owner_id!=w.owner || live.strength<=0 ||
            (live.flags&YR_TECHNO_IN_LIMBO)) {windows.erase(it);return;}
        const auto style=sites.enabled.find(w.type);
        if (style==sites.enabled.end()) {windows.erase(it);return;}
        const auto& b=style->second;
        const unsigned relation=m.flags&YR_B_MARKER_OWN ? 1 : m.flags&YR_B_MARKER_ALLY ? 2 : 4;
        if (!(m.flags&YR_B_MARKER_OBSERVER) && !(b.audience&relation)) return;
        // Only the visible building's unexpired receipts. The host grants
        // this marker after fog, disguise, hidden and lifetime checks.
        unsigned n=w.head;
        for (size_t left=w.slots.size();left;--left) {
            const auto& item=w.slots[n];
            const auto age=e.tick-item.due;
            if (age>Life) break;
            PhobosDisplay::Digits label;
            if (age>=0 && label.money(item.amount)) {
                label.paint(*m.render,int64_t(e.position.x)+b.x,
                    int64_t(e.position.y)+b.y-(age>5?age:0),1,
                    item.amount>0 ? 0xff00ff00u : 0xffff0000u,false);
            }
            n=n ? n-1:unsigned(w.slots.size()-1);
        }
    }
};
}
