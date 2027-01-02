// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "p11_digits.h"
#include "local_events_api.h"
#include "type_values.h"
#include <unordered_map>
#include <vector>

namespace PhobosDisplay {
// Offline presentation only. Never infer the victim from the attacker's
// house. Damage and shield notifications use different reference fields.
struct DamageLabels {
    static constexpr int Life=75;
    struct Entry { int tick=-1,loss{}; };
    struct Window {
        int id,kind,type,owner,last;
        Entry hull{},heal{},shield{};
    };
    std::unordered_map<uint64_t,Window> windows;
    std::vector<unsigned char> visible;
    void begin(int count) noexcept {
        windows.clear();
        visible.clear();
        if (count>0) try { visible.resize(count); } catch (...) {}
    }
    void bind(const PhobosRules::Rules& wh,int i) noexcept {
        // Read each configured key consistently even after a failed allocation.
        using namespace YRpp::Ini;
        int hidden=0;
        auto parse=[&](auto text){return PhobosRules::Text::ParseBool(text,hidden);};
        try {
            auto result=Read<80>(wh.ini,wh.section,"HiddenDamageNumbers",YR_INI_RULES,YR_INI_MAP,parse);
            if (result==Result::Missing)
                result=Read<80>(wh.ini,wh.section,"HiddenDamageNumbers",YR_INI_ART,YR_INI_ART,parse);
            if (unsigned(i)<visible.size()) visible[i]=result!=Result::Invalid && !hidden;
        } catch (...) {if (unsigned(i)<visible.size()) visible[i]=0;}
    }
    void notice(const YR_LocalNoticeV1* n,uint64_t generation) noexcept {
        if (windows.empty()) return;
        if (!n || n->struct_size<sizeof(*n) || n->channel==YR_NOTICE_SESSION) windows.clear();
        else if (n->channel==YR_NOTICE_OBJECT && generation==n->generation)
            windows.erase(n->subject.registration);
    }
    static bool current(const YR_TechnoReaderV1* r,const YR_TechnoRefV1& victim,
                        int type,YR_TechnoSnapshotV1& live) noexcept {
        YR_SessionInfoV1 game{};
        YR_OwnerInfoV1 owner{};
        return r && r->struct_size>=offsetof(YR_TechnoReaderV1,read_session)+sizeof(r->read_session) &&
            r->read && r->read_owner && r->read_session &&
            r->read_session(&game)==YR_TECHNO_OK && game.generation==victim.generation &&
            game.local_slot>=0 && game.local_id>=0 &&
            r->read(&victim,type,&live)==YR_TECHNO_OK && live.type_index>=0 &&
            live.owner_id==game.local_id && live.strength>0 && !(live.flags&YR_TECHNO_IN_LIMBO) &&
            r->read_owner(&victim,&owner)==YR_TECHNO_OK && owner.id==game.local_id &&
            owner.slot==game.local_slot && !(owner.flags&YR_OWNER_DEFEATED);
    }
    static int amount(const YR_BEventV1& e) noexcept {
        if (e.struct_size<sizeof(e)) return 0;
        if (e.stage==YR_B_DAMAGED) return e.original;
        if (e.stage!=YR_B_SETTLED || e.kind!=YR_B_SETTLED_SHIELD) return 0;
        // Mix ShieldClass::ReceiveDamage displays the signed value after
        // limits, before subtracting HP. An explicit zero suppresses a
        // forced break. Older hosts only report the positive loss.
        const auto& detail=e.data.shield_settled;
        if (detail.struct_size>=sizeof(detail)) return detail.display;
        return e.original>0 ? e.original : 0;
    }
    void receive(const YR_BEventV1& e,const YR_TechnoReaderV1* reader,uint64_t generation,
                 int ordinal) noexcept {
        const int loss=amount(e);
        if (!loss || !generation || e.tick<0 || unsigned(ordinal)>=visible.size() || !visible[ordinal]) return;
        const bool shield=e.stage==YR_B_SETTLED;
        const auto& v=shield ? e.actor : e.target;
        if (!v.registration || v.generation!=generation || unsigned(v.kind)>YR_TECHNO_BUILDING ||
            v.id<0) return;
        YR_TechnoSnapshotV1 live{};
        if (!current(reader,v,YR_TECHNO_ANY_TYPE,live)) {windows.erase(v.registration);return;}
        try {
            // At most one latest confirmed number per channel. A hit with
            // shield spill never hides its corresponding hull amount.
            Window fresh{v.id,v.kind,live.type_index,live.owner_id,e.tick};
            auto& w=windows.try_emplace(v.registration,fresh).first->second;
            if (w.id!=v.id || w.kind!=v.kind || w.type!=live.type_index ||
                w.owner!=live.owner_id || e.tick<w.last) w=fresh;
            w.last=e.tick;
            auto& entry=shield ? w.shield : loss<0 ? w.heal : w.hull;
            entry={e.tick,loss};
        } catch (...) {windows.erase(v.registration);}
    }
    void draw(const YR_BEventV1& e,const YR_TechnoReaderV1* reader,uint64_t generation) noexcept {
        if (windows.empty() || !generation || e.struct_size<sizeof(e) || e.stage!=YR_B_MARKER ||
            e.kind!=YR_B_MARKER_AFTER || e.actor.generation!=generation) return;
        const auto it=windows.find(e.actor.registration);
        if (it==windows.end()) return;
        const auto& w=it->second;
        const auto& m=e.data.marker;
        YR_TechnoSnapshotV1 live{};
        if (e.actor.id!=w.id || e.actor.kind!=w.kind || e.owner.generation!=generation ||
            e.owner.id!=w.owner || !(m.flags&YR_B_MARKER_OWN) || (m.flags&YR_B_MARKER_OBSERVER) ||
            m.strength<=0 || e.tick<w.last || e.tick-w.last>Life ||
            !current(reader,e.actor,w.type,live) || live.type_index!=w.type || live.owner_id!=w.owner) {
            windows.erase(it);return;
        }
        if (!m.render || !m.render->blend) return;
        const auto emit=[&](const Entry& item,int dx,uint32_t rgb) {
            if (item.tick<0 || e.tick-item.tick>Life) return;
            Digits label;
            if (label.damage(item.loss))
                label.paint(*m.render,int64_t(e.position.x)+dx,int64_t(e.position.y)+m.offset-37-
                    (e.tick-item.tick)/2,1,rgb,false,0xff808080u);
        };
        emit(w.hull,0,0xffff0000u);
        emit(w.shield,-32,w.shield.loss>0 ? 0xff16ffffu : 0xff00a0ffu);
        emit(w.heal,32,0xff00ff00u);
    }
};
}
