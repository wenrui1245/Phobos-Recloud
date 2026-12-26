// SPDX-License-Identifier: GPL-3.0-or-later
namespace PreShot {
void Bind(State& s,const Rules& w,int index) {
    if (!s.delay.handle) return;
    DelayedFire::Rule r;
    if (YRpp::Ini::Read<80>(w.ini,w.section,"DelayedFire.Duration",YR_INI_RULES,YR_INI_MAP,
        [&](auto text) {
            std::array<int,2> v;
            unsigned n{};
            if (!YRpp::Ini::List(text,v,n,[](auto t,int& i) {
                return Text::ParseInt(t,i) && i>=0 && i<=INT_MAX/2;
            })) return false;
            if (n==2 && v[1]<v[0]) return false;
            r.low=v[0];r.span=n==2 ? v[1]-v[0]:0;
            return true;
        })!=Result::Applied) return;
    r.skip=w.flag("DelayedFire.SkipInTransport",0)!=0;
    r.pause=w.flag("DelayedFire.PauseFiringSequence",0)!=0;
    r.initial=w.flag("DelayedFire.OnlyOnInitialBurst",0) && w.number("Burst",1,1,INT_MAX)>1;
    w.text("DelayedFire.Animation",r.anim);
    w.text("DelayedFire.OpenToppedAnimation",r.transport);
    if (*r.anim || *r.transport) {
        if (w.flag("DelayedFire.AnimIsAttached",1)) {
            r.flags|=2;r.remove=w.flag("DelayedFire.RemoveAnimOnNoDelay",0)!=0;
        }
        if (w.flag("DelayedFire.CenterAnimOnFirer",0)) r.flags|=1;
        else YRpp::Ini::Read<100>(w.ini,w.section,"DelayedFire.AnimOffset",YR_INI_RULES,YR_INI_MAP,
            [&](auto text) {
                std::array<int,3> v;
                if (!YRpp::Ini::Integers(text,v) || std::abs(int64_t(v[0]))>32767 ||
                    std::abs(int64_t(v[1]))>32767 || std::abs(int64_t(v[2]))>32767) return false;
                r.flags|=4;r.offset=v;
                return true;
            });
        if ((r.flags&4) && w.flag("DelayedFire.AnimOnTurret",1)) r.flags|=8;
    }
    s.delay.rules.emplace(index,r);
}
bool Match(const YR_TechnoRefV1& a,const YR_TechnoRefV1& b) noexcept {
    return a.id==b.id && a.generation==b.generation && a.registration==b.registration && a.kind==b.kind;
}
uint64_t Pair(int lo,int hi) noexcept {return uint32_t(lo)|(uint64_t(uint32_t(hi))<<32);}
int32_t __cdecl Gate(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_PRE_FIRE || !e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& book=s.delay;
    if (!book.handle) return YR_B_PASS;
    const auto& d=e->data.scene;
    auto set=[&](int n){out->value=n;return YR_B_SET;};
    if (e->kind==9) {
        const auto ref=book.releasing;
        const bool same=Match(book.requester,e->actor);
        book.releasing={};book.requester={};
        if (same && ref.registration && ref.id==e->instance && ref.registration==Pair(d.palette,d.brightness) &&
            ref.generation==Pair(d.layer,d.observer)) return set(1);
        return YR_B_PASS;
    }
    book.releasing={};book.requester={};
    if (!s.runs.ready || (book.rules.empty() && book.rows.empty())) return YR_B_PASS;
    const int channel=(d.flags>>16)&1;
    auto it=book.rows.find(DelayedFire::key(e->actor.id,channel));
    if (it!=book.rows.end() && !Match(it->second.actor,e->actor)) return YR_B_PASS;
    if (e->kind==3 || e->kind==2) {
        if (it==book.rows.end()) return YR_B_PASS;
        const auto saved=it->second.anim;
        book.retireChannel(e->actor.id,channel);
        if (!saved.registration) return YR_B_PASS;
        book.releasing=saved;book.requester=e->actor;
        return set(saved.id);
    }
    if (e->actor.generation!=e->owner.generation || unsigned(e->owner.slot)>=32 || e->owner.id<0 ||
        d.frame<0 || unsigned(d.resource)>=DelayedFire::slotCount || e->type_index<0) return YR_B_PASS;
    const int id=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->type_index);
    const auto found=book.rules.find(id);
    if (e->kind==16) {
        if (it==book.rows.end()) return set(0);
        const auto& t=it->second.timer;
        YR_TechnoSnapshotV1 actor{};
        const bool same=s.reader && s.reader->read(&e->actor,-1,&actor)==YR_TECHNO_OK &&
            t.type==actor.type_index && t.house==e->owner.slot && t.owner==e->owner.id &&
            t.weapon==id && t.slot==d.resource && t.shot==d.frame &&
            t.target==(e->target.registration ? e->target.id:0) &&
            t.target_kind==(e->target.registration ? int(e->target.kind):-1) &&
            (e->target.registration || (t.x==e->position.x && t.y==e->position.y && t.z==e->position.z));
        if (same) return set(0);
        const auto anim=it->second.anim;book.retireChannel(e->actor.id,channel);
        if (!anim.registration) return set(0);
        book.releasing=anim;book.requester=e->actor;return set(anim.id);
    }
    const bool seated=(d.flags&3)!=0;
    if (found==book.rules.end() || (seated && found->second.skip) || (d.frame && found->second.initial)) {
        if (it!=book.rows.end() && e->kind==1) return set(3);
        return YR_B_PASS;
    }
    const auto& r=found->second;
    const auto sameAim=[&](const DelayedFire::Timer& t) {
        return t.target==(e->target.registration ? e->target.id : 0) &&
            t.target_kind==(e->target.registration ? int(e->target.kind) : -1) &&
            (e->target.registration || (t.x==e->position.x && t.y==e->position.y && t.z==e->position.z));
    };
    if (e->kind==14 || e->kind==15) {
        if (it==book.rows.end()) return set(0);
        const auto& t=it->second.timer;
        const bool same=t.house==e->owner.slot && t.owner==e->owner.id && t.weapon==id &&
            t.slot==d.resource && t.shot==d.frame && sameAim(t);
        return set(same && (e->kind==14 || uint32_t(e->tick)-uint32_t(t.start)>=uint32_t(t.duration)));
    }
    if (e->kind==1) {
        YR_TechnoSnapshotV1 a{};
        if (s.reader->read(&e->actor,-1,&a)!=YR_TECHNO_OK || a.strength<=0 ||
            a.owner_id!=e->owner.id || a.type_index<0) return YR_B_PASS;
        if (it!=book.rows.end()) {
            const auto& t=it->second.timer;
            if (t.house==e->owner.slot && t.owner==a.owner_id && t.type==a.type_index && t.weapon==id &&
                t.slot==d.resource && t.shot==d.frame && sameAim(t)) {
                if (uint32_t(e->tick)-uint32_t(t.start)>=uint32_t(t.duration)) return set(3);
                return set(r.pause ? 2:1);
            }
            book.retireChannel(e->actor.id,channel);
        }
        if (book.rows.size()>=DelayedFire::limit) return set(r.pause ? 2:1);
        DelayedFire::Row row{e->actor,{},{a.type_index,e->owner.slot,a.owner_id,id,d.resource,d.frame,e->tick,r.low,
            channel,e->target.registration ? e->target.id : 0,e->target.registration ? int(e->target.kind) : -1,
            e->position.x,e->position.y,e->position.z}};
        book.rows.emplace(DelayedFire::key(e->actor.id,channel),row);book.digest^=DelayedFire::word(row);
        return set(4);
    }
    if (it==book.rows.end()) return YR_B_PASS;
    auto& row=it->second;
    auto& t=row.timer;
    if (t.start!=e->tick || t.weapon!=id || t.slot!=d.resource || t.shot!=d.frame ||
        t.house!=e->owner.slot || t.owner!=e->owner.id) return YR_B_PASS;
    switch (e->kind) {
        case 4:return set(r.span);
        case 5:
            if (unsigned(d.palette)>unsigned(r.span)) return YR_B_PASS;
            book.digest^=DelayedFire::word(row);
            t.duration=r.low+d.palette;
            book.digest^=DelayedFire::word(row);
            return set(0);
        case 6: {
            const auto name=seated && *r.transport ? r.transport:r.anim;
            if (!*name || (r.remove && !book.refs)) return YR_B_PASS;
            const int anim=s.ops->asset(e->actor.generation,YR_TYPE_ANIM,name,-1);
            if (anim>=0) return set(anim);
            break;
        }
        case 7:return set(r.flags);
        case 8: {
            const auto serial=Pair(d.palette,d.brightness);
            if (r.remove && book.refs && e->instance>0 && serial && Pair(d.layer,d.observer)==e->actor.generation) {
                row.anim={e->actor.generation,serial,e->instance,YR_REF_ANIM};
                return set(0);
            }
            break;
        }
        case 10:case 11:case 12:return set(r.offset[e->kind-10]);
    }
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
}
