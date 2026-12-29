// SPDX-License-Identifier: GPL-3.0-or-later
// X097. Binding shares the local laser mount reader, never its local
// visibility decisions, history, clock, RNG or render subscription.
namespace MotionArt {
using Book=PhobosTrails::Animated;
using Point=PhobosTrails::Point;
bool Names(State& s,const Rules& r,const char* name,Book::Choices& ids) {
    return YRpp::Ini::Read<32770>(r.ini,r.section,name,YR_INI_ART,YR_INI_ART,[&](std::string_view list) {
        if (!IndexAnims(s,r.ini)) return false;
        // One bounded lookup per actual configured choice. Reject a bad
        // list as a whole: dropping a name can turn directions into RNG.
        for (;;) {
            const auto split=list.find(',');
            const auto key=YRpp::Ini::Trim(list.substr(0,split));
            if (key.empty() || key.size()>127 || ids.size()>=256) return false;
            auto it=s.animNames.find(Fold(key));
            if (it==s.animNames.end() || it->second<0) return false;
            ids.push_back(it->second);
            if (split==list.npos) return true;
            list.remove_prefix(split+1);
        }
    })!=Result::Invalid;
}
void Catalog(State& s,const Rules& c) {
    if (s.trails.catalogRead) return;
    // Each registered style is shared across many unit/projectile mounts.
    // Enumerate art keys once at type configuration, never while flying.
    if (s.entries && s.entries->keys) {
        ClientKeys keys;
        s.entries->keys(c.ini.context,YR_INI_ART,"LaserTrailTypes",ClientKeys::Visit,&keys);
        if (!keys.failed) for (const auto& k:keys.names) {
            char name[128]{};
            if (Rules{c.ini,"LaserTrailTypes"}.text(k.c_str(),name,YR_INI_ART,YR_INI_ART)==Result::Applied &&
                *name && _stricmp(name,"none") && _stricmp(name,"<none>"))
                s.trails.define(Rules{c.ini,name});
        }
    }
    s.trails.catalogRead=true;
}
void Bind(State& s,const Rules& c,uint64_t key) noexcept try {
    Catalog(s,c);
    using Runtime=PhobosTrails::Runtime;
    const bool free=(key&(Runtime::bullet|Runtime::debris))!=0;
    auto& book=s.motionArt;
    book.types.erase(key);
    Book::List list;
    unsigned budget=0;
    s.trails.bind(c,key,[&](const Rules& r,const PhobosTrails::Style& style) {
        if (!s.delivery || !s.cargo.modules || !s.cargo.modules->persist ||
            (free ? !s.trailPlan : !s.mealMotion)) return;
        Book::Mount m{style.flh,style.length,style.turret,style.vertical,
            style.cloak,style.pod,style.hideable};
        m.detect=!free && style.cloak && style.detect;
        book.needsSight|=m.detect;
        // Only Technos have Move / AttackMove transitions. Mix calls
        // LaserTrailClass::Update directly for bullets and VoxelAnims.
        if (!free && !Names(s,r,"Anim.Start",m.start)) return;
        if (!Names(s,r,"Anim.While",m.step)) return;
        if (!free && !Names(s,r,"Anim.Stop",m.stop)) return;
        // A transition and a distance crossing may coincide. Do not
        // truncate the later mounts after taking a subset of the rolls.
        const unsigned rows=unsigned(!m.start.empty() || !m.stop.empty())+unsigned(!m.step.empty());
        if (rows) {budget+=rows;list.push_back(std::move(m));}
    },free ? s.trailPaint!=0 : s.trailMotion!=0);
    if (budget && budget<=32) {
        if (key&Runtime::bullet) book.free.shots=true;
        book.types.emplace(key,std::move(list));
    }
} catch (...) {s.motionArt.types.erase(key);}
// Reuse the committed layer pass and the existing synchronized animation
// emitter. Only actors with actual AE animation mounts get a direct cache.
void PublishAttached(State& s,const YR_BEventV1& e,const PhobosTrails::Runtime::List& styles) {
    Book::List list;
    if (s.mealMotion && s.delivery && s.cargo.modules && s.cargo.modules->persist && s.ops && s.ops->asset) {
        for (const auto& style:styles) {
            if (!style.animation || !style.lease) continue; // old host: decline only dynamic animation addition
            auto& cached=s.motionArt.resolved[style.animation.get()];
            if (!cached.source || cached.generation!=e.actor.generation) {
                cached={};cached.source=style.animation;cached.generation=e.actor.generation;
                auto choices=std::make_shared<Book::ChoiceSet>();
                const auto names=[&](const std::vector<std::string>& source,Book::Choices& target) {
                    for (const auto& name:source) {
                        const int id=s.ops->asset(e.actor.generation,YR_TYPE_ANIM,name.c_str(),-1);
                        if (id<0 || target.size()>=256) return false;
                        target.push_back(id);
                    }
                    return true;
                };
                cached.valid=names(style.animation->start,choices->start) && names(style.animation->step,choices->step) &&
                    names(style.animation->stop,choices->stop);
                if (cached.valid) {
                    cached.mount={style.flh,style.length,style.turret,style.vertical,
                        style.cloak,style.pod,style.hideable};
                    cached.mount.detect=style.cloak && style.detect;
                    s.motionArt.needsSight|=cached.mount.detect;
                    cached.mount.shared=std::move(choices);
                }
            }
            if (!cached.valid) continue;
            auto mount=cached.mount;mount.lease=style.lease;
            if (!mount.starts().empty() || !mount.steps().empty() || !mount.stops().empty()) list.push_back(std::move(mount));
        }
    }
    s.motionArt.setAttached(e.actor,e.type_index,std::move(list));
}
unsigned Facing(double x,double y) noexcept {
    // DirStruct::SetRadian<65536>, GetFacing<8>. East corresponds to 2.
    const auto raw=16384+int(std::atan2(y,x)/(-6.28318530717958647692/65536.));
    return ((unsigned(raw)+4096)>>13)&7;
}
int32_t __cdecl FreeStep(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    using Runtime=PhobosTrails::Runtime;
    if (!user || !e || e->struct_size<sizeof(*e) || e->stage!=YR_B_TRAIL_PLAN ||
        e->data.trail.struct_size<sizeof(e->data.trail) || e->instance<=0 || e->type_index<0 ||
        (e->kind!=YR_B_PROJECTILE && e->kind!=YR_B_DEBRIS)) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& book=s.motionArt;
    auto& free=book.free;
    const auto& d=e->data.trail;
    const bool shot=e->kind==YR_B_PROJECTILE;
    const int id=e->instance;
    if (d.removed) {
        if (!s.trails.active.empty()) s.trails.active.erase((shot ? Runtime::bullet : Runtime::debris)|uint32_t(id));
        free.retire(id);return YR_B_PASS;
    }
    if (!d.generation || e->tick<0 || (e->owner.generation && e->owner.generation!=d.generation)) return YR_B_PASS;
    uint64_t key{};
    if (shot) {
        if ((!s.trails.hasShots && !free.shots) || !s.ops || !s.ops->asset) return YR_B_PASS;
        const int ordinal=s.ops->asset(d.generation,YR_TYPE_BULLET,nullptr,e->type_index);
        if (ordinal<0) return YR_B_PASS;
        key=Runtime::bullet|uint32_t(ordinal);
    } else {
        if (s.actors.debrisTrails.empty() || !d.type_name) return YR_B_PASS;
        const auto it=s.actors.debrisTrails.find(d.type_name);
        if (it==s.actors.debrisTrails.end()) return YR_B_PASS;
        key=it->second;
    }
    // A hidden tail, an unavailable renderer or a presentation allocation
    // failure must never alter the synchronized animation schedule below.
    if (s.trails.types.contains(key)) try {s.trails.observe(*e,key,local.hideTrails);} catch (...) {}
    if (!out || out->struct_size<sizeof(*out) || !s.trailPlan || (shot && !free.shots)) return YR_B_PASS;
    auto mounts=book.types.find(key);
    if (mounts==book.types.end() || mounts->second.empty()) return YR_B_PASS;
    const auto& list=mounts->second;
    const auto type=uint32_t(e->type_index)|(shot ? 0u : 0x80000000u);
    auto it=free.live.find(id);
    if (it!=free.live.end() && (d.rebase || it->second.type!=type || it->second.anchors.size()!=list.size() ||
        e->tick<it->second.tick || int64_t(e->tick)-it->second.tick>1)) {
        free.retire(id);it=free.live.end();
    }
    if (it==free.live.end()) {
        if (list.size()>Book::FreeBook::limit-free.used) return YR_B_PASS;
        Book::FreeBook::Entry fresh{-1,type};
        fresh.anchors.assign(list.size(),shot ? d.source : e->position);
        it=free.live.emplace(id,std::move(fresh)).first;
        free.used+=uint32_t(list.size());
    }
    auto& t=it->second;
    if (t.tick==e->tick) return YR_B_PASS;
    t.tick=e->tick;free.digest^=t.hash;t.hash=Book::FreeBook::seed(id,t);
    const auto p=e->position;
    uint32_t count=0;
    book.mask=book.detectionMask=0;
    // Once per committed movement, only actual animation mounts (<=32).
    // Each list can have a different length, direction and RNG policy.
    for (size_t i=0;i<list.size();++i) {
        const auto& m=list[i];
        auto& a=t.anchors[i];
        const double x=double(p.x)-a.x,y=double(p.y)-a.y,z=double(p.z)-a.z;
        if (x*x+y*y+z*z>double(m.length)*m.length) {
            const auto& choices=m.steps();
            if (!d.invisible && !choices.empty() && (!m.vertical || std::abs(x)>16. || std::abs(y)>16.)) {
                if (m.hideable && s.visuals.draw) book.mask|=1u<<count;
                auto& row=book.output[count++];
                const auto n=uint32_t(choices.size());
                if (n%8) row={p,n,choices.data()};
                else row={p,1,&choices[(Facing(x,y)+n/8)%n]};
            }
            a=p;
        }
        t.hash=Book::FreeBook::add(t.hash,a);
    }
    free.digest^=t.hash;
    if (!count) return YR_B_PASS;
    book.pending={d.generation,0,id,e->kind};book.pendingTick=e->tick;
    out->value=1;out->emissions=book.output;out->count=count;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
int32_t __cdecl Receipt(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) ||
        (e->stage!=YR_B_MOTION_RESULT && e->stage!=YR_B_TRAIL_RESULT)) return YR_B_PASS;
    auto& b=static_cast<State*>(user)->motionArt;
    const auto& d=e->data.emission;
    if (!b.refs || !(b.mask|b.detectionMask) || unsigned(d.ordinal)>=32 || b.pendingTick!=e->tick ||
        b.pending.id!=e->instance) return YR_B_PASS;
    if (e->stage==YR_B_TRAIL_RESULT) {
        if (b.pending.registration || b.pending.kind!=e->kind ||
            (e->owner.generation && b.pending.generation!=e->owner.generation)) return YR_B_PASS;
    } else if (b.pending.id!=e->actor.id || b.pending.kind!=e->actor.kind ||
        b.pending.registration!=e->actor.registration || b.pending.generation!=e->actor.generation ||
        b.pending.generation!=e->owner.generation) return YR_B_PASS;
    const unsigned bit=1u<<d.ordinal;
    const bool blocked=(b.detectionMask&bit) && !b.detected(*e);
    b.detectionMask&=~bit;
    if (!(b.mask&bit) && !blocked) return YR_B_PASS;
    b.mask&=~bit;
    if (d.status!=YR_SIM_SAMPLED || d.created<=0 || d.animation<0) return YR_B_PASS;
    const auto& p=b.output[d.ordinal].position;
    if (p.x!=e->position.x || p.y!=e->position.y || p.z!=e->position.z) return YR_B_PASS;
    YR_ObjectRefV1 key{};
    if (b.refs->find(YR_REF_ANIM,d.created,&key)==1 && key.kind==YR_REF_ANIM &&
        key.id==d.created && key.registration && key.generation==b.pending.generation) {
        b.display.insert_or_assign(unsigned(key.id)&4095,Book::Stamp{key,d.animation,blocked});
        b.hasCloaked|=blocked;
    }
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
int32_t __cdecl Dispatch(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    // P02 owns harvest. It also receives notifications with a null reply.
    OreMotion(user,e,out);
    if (!user || !e || e->struct_size<sizeof(*e) || e->stage!=YR_B_MOTION_PLAN) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& b=s.motionArt;
    b.mask=b.detectionMask=0;
    if (!s.mealMotion || (b.types.empty() && b.actors.empty() && b.attached.empty())) return YR_B_PASS;
    const auto& ref=e->actor;
    const int id=e->instance;
    const auto& d=e->data.motion;
    if (id<=0 || id!=ref.id || !ref.generation || !ref.registration) return YR_B_PASS;
    auto it=b.actors.find(id);
    const bool same=it!=b.actors.end() && it->second.ref.registration==ref.registration &&
        it->second.ref.generation==ref.generation;
    if (d.removed) {
        const auto mount=b.attached.find(id);
        if (same || (mount!=b.attached.end() && mount->second.ref.generation==ref.generation &&
            mount->second.ref.registration==ref.registration)) b.forget(id);
        return YR_B_PASS;
    }
    if (e->owner.generation!=ref.generation || e->owner.slot<0 || e->owner.id<0 ||
        e->tick<0 || e->type_index<0 || unsigned(ref.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    const auto addition=b.attached.find(id);
    const Book::List* configured=nullptr;
    bool configuredAttached=false;
    if (addition!=b.attached.end()) {
        const auto& extra=addition->second;
        if (extra.ref.generation==ref.generation && extra.ref.registration==ref.registration &&
            extra.ref.kind==ref.kind && extra.type==e->type_index) {configured=&extra.mounts;configuredAttached=true;}
        else b.forget(id);
    }
    if (!configured) {
        it=b.actors.find(id); // forget may have invalidated the original iterator
        // Restore retains AE anchor/serial state before the host republishes
        // its layer list. Do not reinterpret those anchors as intrinsic mounts.
        if (it!=b.actors.end() && it->second.hasAttached) {
            if (PhobosAttach::Trails()) return YR_B_PASS;
            b.retire(id);it=b.actors.end();
        }
        const auto cfg=b.types.find(uint64_t(e->type_index)*4+ref.kind);
        if (cfg!=b.types.end()) configured=&cfg->second;
    }
    if (!configured) {
        if (it!=b.actors.end()) b.retire(id);
        return YR_B_PASS;
    }
    if (!out || out->struct_size<sizeof(*out) || (!s.animsReady && !configuredAttached)) return YR_B_PASS;
    const auto& mounts=*configured;
    const auto n=uint32_t(mounts.size());
    if (it!=b.actors.end()) {
        const auto& t=it->second;
        if (!same || t.ref.kind!=ref.kind || t.type!=e->type_index || t.anchors.size()!=n ||
            e->tick<t.tick || e->tick-t.tick>1) {
            b.retire(id);it=b.actors.end();
        } else if (t.tick==e->tick) return YR_B_PASS;
    }
    if (it==b.actors.end()) {
        if (b.used+n>Book::limit) return YR_B_PASS;
        Book::Track t{ref,e->type_index,e->owner.slot,e->owner.id,e->tick};
        t.anchors.resize(n);t.leases.reserve(n);
        for (const auto& mount:mounts) {t.leases.push_back(mount.lease);t.hasAttached|=mount.lease!=0;}
        it=b.actors.emplace(id,std::move(t)).first;
        b.used+=n;
    }
    auto& t=it->second;
    const bool capture=t.slot!=e->owner.slot || t.owner!=e->owner.id;
    t.tick=e->tick;t.slot=e->owner.slot;t.owner=e->owner.id;
    b.digest^=t.hash;t.hash=Book::begin(t);
    uint32_t count=0;
    // One pose sample per configured FLH. Each mount may be on a
    // different turret and has its own distance threshold and mission edge.
    for (uint32_t i=0;i<n;++i) {
        auto& a=t.anchors[i];
        const auto& m=mounts[i];
        const bool moving=d.moving_order!=0;
        const bool edge=moving!=a.moving;
        a.moving=moving;
        YR_BMotionSampleV1 sample{sizeof(sample)};
        if (!d.sample || (d.spawn_owner>0 && !d.airborne && !(e->original&YR_B_MOTION_MISSILE)) || (d.cloaked && !m.cloak) ||
            d.sample(m.flh,unsigned(m.turret)|(m.pod ? 2u : 0u),&sample)!=1 ||
            sample.struct_size<sizeof(sample) || sample.underground || (m.pod && !sample.drop_pod)) {
            a={Point{},false,moving};
        } else {
            const Point p=sample.point;
            const Point prev=a.valid && !capture ? a.last : p;
            const double x=double(p.x)-prev.x,y=double(p.y)-prev.y,z=double(p.z)-prev.z;
            auto emit=[&](const Book::Choices& v) {
                const auto size=uint32_t(v.size());
                if (!size) return;
                if (m.hideable && s.visuals.draw) b.mask|=1u<<count;
                if (d.cloaked && m.detect && s.visuals.draw) b.detectionMask|=1u<<count;
                auto& row=b.output[count++];
                if (size%8) row={p,size,v.data()};
                else row={p,1,&v[(Facing(x,y)+size/8)%size]};
            };
            if (edge) emit(moving ? m.starts() : m.stops());
            if (!a.valid || capture || (d.uncloaking && !m.cloak)) a={p,true,moving};
            else if (x*x+y*y+z*z>double(m.length)*m.length) {
                if (!m.vertical || std::abs(x)>16. || std::abs(y)>16.) emit(m.steps());
                a.last=p;
            }
        }
        t.hash=Book::add(t.hash,a,m.lease);
    }
    b.digest^=t.hash;
    if (!count) return YR_B_PASS;
    b.pending=ref;b.pendingTick=e->tick;
    out->value=1;out->emissions=b.output;out->count=count;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
}
