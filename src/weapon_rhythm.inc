// SPDX-License-Identifier: GPL-3.0-or-later
namespace Rhythm {
using Table=State::Rhythm;
int Abilities(const Rules& c,const char* key) {
    int bits=0;
    // One bounded pass per list at type bind. Other abilities may coexist.
    YRpp::Ini::Read<2048>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view list) {
        int next=0;
        while (!list.empty()) {
            const auto i=list.find(',');
            auto word=YRpp::Ini::Trim(list.substr(0,i));
            if (word.empty()) return false;
            if (word.size()==6 && !_strnicmp(word.data(),"RELOAD",6)) next|=1;
            if (word.size()==12 && !_strnicmp(word.data(),"EMPTY_RELOAD",12)) next|=2;
            if (i==list.npos) break;
            list.remove_prefix(i+1);
            if (list.empty()) return false;
        }
        bits=next;
        return true;
    });
    return bits;
}
void Bind(State& s,const Rules& c,const Rules& g,int kind,int index) noexcept {
    auto& t=s.rhythm;
    const auto key=uint64_t(index)*4+kind;
    if (s.history.enabled && s.burstControl) {
        if (t.allRecount<0) t.allRecount=g.flag("RecountBurst",0);
        if (c.flag("RecountBurst",t.allRecount)) try {t.recount.insert(key);} catch (...) {t.recount.erase(key);}
        else t.recount.erase(key);
    }
    if (s.reloadTime) {
        t.reload.erase(key);
        try {
            const int veteran=Abilities(c,"VeteranAbilities");
            const int elite=veteran|Abilities(c,"EliteAbilities");
            if (elite) {
                if (!t.defaults) {
                    t.normal=g.real("VeteranReload",1.,-DBL_MAX,DBL_MAX);
                    t.empty=g.real("VeteranEmptyReload",t.normal,-DBL_MAX,DBL_MAX);
                    t.defaults=true;
                }
                Table::Scale r{veteran,elite,c.real("VeteranReload",t.normal,-DBL_MAX,DBL_MAX),
                    c.real("VeteranEmptyReload",t.empty,-DBL_MAX,DBL_MAX)};
                if (r.normal!=1. || r.empty!=1.) t.reload.emplace(key,r);
            }
        } catch (...) {t.reload.erase(key);}
    }
    if (!((kind==YR_TECHNO_UNIT && s.timer) || (kind==YR_TECHNO_BUILDING && s.burstControl))) return;
    char image[128]{};
    const PhobosVisual::Art art{{c.ini,c.text("Image",image)==Result::Applied ? image:c.section}};
    if (kind==YR_TECHNO_BUILDING) {
        t.skip.erase(index);
        if (!art.flag("IsAnimDelayedBurst",true)) try {t.skip.emplace(index);} catch (...) {}
    } else {
        t.vehicles.erase(index);
        const int fire=art.number("FireUp",0,65534,-1);
        if (fire>=0) try {t.vehicles.emplace(index,Table::Windup{fire,art.flag("FireUp.ResetInRetarget",true)});} catch (...) {}
    }
}
int ShooterType(const State& s,const YR_BEventV1& e) noexcept {
    YR_TechnoSnapshotV1 a{};
    return s.reader && s.reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&a)==YR_TECHNO_OK &&
        a.strength>0 ? a.type_index : -1;
}
// The host provides ID/slot, authoritative tick and committed sequence gaps.
// Repeated polling performs no rolling, stepping or allocation.
int Timeline(State& s,const YR_BEventV1& e,YR_BReplyV1& r) noexcept {
    auto& book=s.history;
    const auto& d=e.data.scene;
    const bool burst=e.stage==YR_B_BURST_CONTROL;
    const bool frame=!burst && e.kind==YR_B_CHARGE_FRAME;
    const bool idle=burst && e.kind==YR_B_BURST_IDLE;
    const bool fired=burst && e.kind==YR_B_BURST_FIRED;
    const bool switching=burst && e.kind==YR_B_BURST_SWITCH;
    const bool launch=!burst && e.kind==YR_B_FIRE_SEQUENCE;
    const bool receipt=!burst && e.kind==YR_B_SEQUENCE_SHOT;
    const bool charged=!burst && e.kind==YR_B_CHARGED;
    if (!book.enabled || !s.runs.ready || !s.reader || e.tick<0 || e.owner.generation!=e.actor.generation ||
        unsigned(e.owner.slot)>=32 || e.owner.id<0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
        !(burst ? s.burstControl && (fired || switching || idle) : s.timer && (frame || charged || launch || receipt)) ||
        ((idle || switching || frame) && book.rows.empty()) ||
        (burst && s.rhythm.recount.empty() && (!fired || book.rows.empty())) ||
        ((launch || receipt) && e.actor.kind!=YR_TECHNO_UNIT && e.actor.kind!=YR_TECHNO_INFANTRY)) return YR_B_PASS;
    if (frame ? d.resource<=0 : idle ? d.frame<=0 :
        d.facing<0 || d.frame<0 || d.layer<1 || (burst ? d.frame<1 || (fired && d.frame>d.layer) : d.frame>=d.layer))
        return YR_B_PASS;
    const int ordinal=frame || idle ? -1 : CombatOrdinal(s,e,YR_TYPE_WEAPON,e.type_index);
    if (!frame && !idle && ordinal<0) return YR_B_PASS;
    const auto it=burst || frame ? s.clocks.end() : s.clocks.find(ordinal);
    const auto* c=it==s.clocks.end() ? nullptr:&it->second;
    if ((launch || receipt) && (!c || !c->within || d.resource<=0 || d.resource>65535)) return YR_B_PASS;
    if (charged && (!c || c->charge.empty()) && book.rows.empty()) return YR_B_PASS;
    YR_TechnoSnapshotV1 a{};
    if (s.reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&a)!=YR_TECHNO_OK || a.strength<=0 ||
        a.type_index<0 || a.owner_id!=e.owner.id) return YR_B_PASS;
    const auto* old=book.find(e,a.type_index);
    auto row=old ? *old:WeaponHistory::Data{a.type_index,e.owner.slot,e.owner.id};
    if (burst) {
        const bool recount=s.rhythm.recount.contains(uint64_t(a.type_index)*4+e.actor.kind);
        if (fired) {
            if (recount && d.frame<d.layer) {
                row.weapon=ordinal;row.shot=d.frame;row.fired=e.tick;
            } else {row.weapon=-1;row.shot=row.fired=0;}
            if (row.sequence!=ordinal || row.next!=d.frame || d.frame>=d.layer) {
                row.sequence=-1;row.next=row.launch=0;
            }
            if (old || !row.empty()) book.put(e,row);
        } else if (recount && row.weapon>=0 && row.weapon!=ordinal &&
                   row.shot==d.frame && e.tick>=row.fired) {
            // Host checks old ROF, idle threshold and remaining Arm.
            r.value=1;r.dx=row.weapon;r.dy=row.fired;
            return YR_B_SET;
        }
    } else if (charged) {
        if (c && !c->charge.empty()) {
            const int delay=c->charge[std::min(size_t(d.frame),c->charge.size()-1)];
            if (delay<=0) return YR_B_PASS;
            row.start=e.tick;row.duration=delay;
        } else row.start=row.duration=0;
        if (old || row.duration) book.put(e,row);
    } else if (frame) {
        if (!row.duration || e.tick<row.start) return YR_B_PASS;
        const int left=std::max(0,row.duration-(e.tick-row.start));
        r.value=std::min(d.resource-1,int(int64_t(left)*d.resource/row.duration));
        if (!left && d.layer<=0) {row.start=row.duration=0;book.put(e,row);}
        return YR_B_SET;
    } else if (receipt) {
        if (e.original==-1) {row.sequence=-1;row.next=row.launch=0;}
        else {
            if (e.original<=0 || e.original>=d.resource || d.frame>=d.layer-1) return YR_B_PASS;
            row.sequence=ordinal;row.next=d.frame+1;row.launch=e.original;
        }
        if (old || row.sequence>=0) book.put(e,row);
    } else {
        if (unsigned(d.brightness)>=unsigned(d.resource) || (!old && book.rows.size()>=book.limit)) return YR_B_PASS;
        int start=e.original;
        if (e.actor.kind==YR_TECHNO_UNIT) {
            auto wind=s.rhythm.vehicles.find(a.type_index);
            if (start!=-1 || wind==s.rhythm.vehicles.end()) return YR_B_PASS;
            start=wind->second.frame;
        }
        if (unsigned(start)>=unsigned(d.resource)) return YR_B_PASS;
        if (d.frame) {
            if (row.sequence!=ordinal || row.next!=d.frame || row.launch>=d.resource) return YR_B_PASS;
            start=row.launch;
        }
        const int wait=c->waits.empty() ? -1 : c->waits[std::min(size_t(d.frame),c->waits.size()-1)];
        if (wait>1000000) return YR_B_PASS;
        r.value=start;r.dx=wait<0 ? -1:wait;r.dy=1;
        return YR_B_SET;
    }
    return YR_B_PASS;
}
int Windup(const State& s,const YR_BEventV1& e,YR_BReplyV1& r) noexcept {
    const auto& d=e.data.scene;
    const auto& rows=s.rhythm.vehicles;
    if (e.actor.kind!=YR_TECHNO_UNIT || rows.empty() || d.frame<0) return YR_B_PASS;
    if (e.kind==YR_B_RETARGET_SEQUENCE) {
        const auto it=rows.find(e.type_index);
        if (it==rows.end()) return YR_B_PASS;
        r.value=it->second.reset || !(d.flags&1);
    } else {
        if (e.original!=-1 || e.type_index<0 || d.facing<0 || d.layer<=d.frame ||
            d.resource<=0 || d.resource>65535 || unsigned(d.brightness)>=unsigned(d.resource)) return YR_B_PASS;
        const auto it=rows.find(ShooterType(s,e));
        if (it==rows.end() || it->second.frame>=d.resource) return YR_B_PASS;
        r.value=it->second.frame;
        r.dx=r.dy=0;
    }
    return YR_B_SET;
}
int32_t __cdecl Event(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING ||
        (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    const auto& t=s.rhythm;
    if (e->stage==YR_B_BURST_CONTROL) {
        if (e->kind!=YR_B_SKIP_CHARGE) return Timeline(s,*e,*out);
        const auto& d=e->data.scene;
        if (!s.burstControl || e->actor.kind!=YR_TECHNO_BUILDING ||
            t.skip.empty() || e->type_index<0 || d.facing<0 || d.frame<=0 || d.frame>=d.layer)
            return YR_B_PASS;
        const int type=ShooterType(s,*e);
        if (!t.skip.contains(type)) return YR_B_PASS;
        // Building attack asks before Fire_At can recount a weapon change.
        // An unfinished burst from the old gun cannot waive the new gun's
        // initial charge. Do not consume or retire history on this query.
        if (!s.history.rows.empty() && s.history.enabled && s.runs.ready &&
            t.recount.contains(uint64_t(type)*4+e->actor.kind)) {
            const auto prior=s.history.rows.find(e->actor.id);
            if (prior!=s.history.rows.end()) {
                const auto& a=prior->second.actor;
                const auto& b=prior->second.data;
                if (a.registration==e->actor.registration && a.generation==e->actor.generation &&
                    a.kind==e->actor.kind && e->owner.generation==a.generation &&
                    b.slot==e->owner.slot && b.owner==e->owner.id && b.type==type &&
                    b.weapon>=0 && b.shot==d.frame && b.fired<=e->tick) {
                    const int gun=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->type_index);
                    if (gun>=0 && gun!=b.weapon) return YR_B_PASS;
                }
            }
        }
        out->value=1;
    } else if (e->stage==YR_B_INFANTRY_RATE) {
        const auto& d=e->data.rate;
        if (!s.infantryRate || e->actor.kind!=YR_TECHNO_INFANTRY || e->type_index<0 || d.stages<=0 ||
            unsigned(d.stage)>=unsigned(d.stages) || unsigned(d.can_rise)>1) return YR_B_PASS;
        const bool eligible=d.reason==0 || d.reason==2 || d.reason==3 || d.reason==4;
        out->value=d.can_rise && !d.deployed && !d.locked && eligible && d.weapon>=0 &&
            d.weapon/2<d.stages ? 1 : -1;
    } else if (e->stage==YR_B_RELOAD_DURATION) {
        const auto& d=e->data.reload;
        if (!s.reloadTime || t.reload.empty() || e->type_index<0 || unsigned(e->kind)>1 ||
            e->original<=0 || (d.rank!=1 && d.rank!=2)) return YR_B_PASS;
        const auto it=t.reload.find(uint64_t(e->type_index)*4+e->actor.kind);
        if (it==t.reload.end()) return YR_B_PASS;
        const auto& r=it->second;
        if (!((d.rank==1 ? r.veteran:r.elite)&(1<<e->kind))) return YR_B_PASS;
        const double k=e->kind ? r.empty:r.normal;
        if (k==1.) return YR_B_PASS;
        const double scaled=e->original*k;
        out->value=scaled<=1. ? 1 : scaled>=INT_MAX ? INT_MAX : int(scaled);
    } else return YR_B_PASS;
    return YR_B_SET;
}
}
