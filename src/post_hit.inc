// SPDX-License-Identifier: GPL-3.0-or-later
// TARGET_TIMING is read-only. All actual movement and detonation remain
// with the host. No second trigger listener or borrowed pointer survives.
void BindPostHit(PostHit& b,const Rules& c,const Rules& global,int index) {
    if (!b.loadout && !b.move) return;
    PostHit::Rule r;
    char name[96]{};
    if (b.loadout && c.text("DeathWeapon.Replace",name)==Result::Applied &&
        _stricmp(name,"none") && _stricmp(name,"<none>")) {
        char source[48]{};
        const auto owner=c.text("DeathWeapon.Replace.Owner",source);
        r.invoker=owner==Result::Applied && !_stricmp(source,"Invoker");
        if (owner==Result::Missing || (owner==Result::Applied &&
            (r.invoker || !_stricmp(source,"Victim") || !_stricmp(source,"Target")))) {
            r.duration=-1;
            if (YRpp::Ini::Read<48>(c.ini,c.section,"DeathWeapon.Replace.Duration",YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view v){return YRpp::Ini::Integer(v,r.duration);})==Result::Invalid ||
                r.duration< -1) r.duration=0;
            if (r.duration) {
                r.weapon=Fold(name);
                b.weapons.try_emplace(r.weapon,-1);
            }
        }
    }
    if (b.move && b.result) {
        // The public step transaction admits one adjacent sample only.
        // Do not silently reduce velocities that cannot be represented.
        if (c.flag("KnockUp",0)) {
            r.range=int(256*c.real("KnockUp.Range",0,0,32767));
            r.speed=int(256*c.real("KnockUp.Speed",0,0,1));
            const double angle=c.real("KnockUp.Angle",45.,-360.,360.);
            if (angle>0 && angle<90 && r.speed) r.slope=std::tan(angle*0.01745329251994329577);
            if (!(r.slope>0 && r.slope<=32768.)) r.range=0;
        }
        if (c.flag("Traction",0)) {
            r.pull=int(256*c.real("Traction.Range",0,0,32767));
            r.rate=int(256*c.real("Traction.Speed",0,0,1));
            if (!r.rate) r.pull=0;
        }
    }
    if ((!r.duration && !r.range && !r.pull) || !ReadAffect(c,r.filter)) return;
    r.receive=!c.flag("ApplyPerTargetEffectsOnDetonate",global.flag("ApplyPerTargetEffectsOnDetonate",1));
    b.rules.emplace(index,std::move(r));
}
bool ProbePost(const State& s,const PostHit::Ref& ref,PostHit::House owner,PostHit::Point at,YR_BShiftProbeV1& probe) {
    if (!s.ops || s.ops->struct_size<offsetof(YR_BOperationsV1,step)+sizeof(s.ops->step) ||
        !s.ops->step || !PostHit::valid(at)) return false;
    probe={sizeof(probe)};
    return s.ops->step(&ref,owner,at,&probe)==1 && probe.struct_size>=sizeof(probe) && !probe.controlled &&
        PostHit::valid(probe.from) && unsigned(probe.facing)<=65535;
}
// Mix Traction charges a whole neighbouring cell at a time. Score the
// eight local offsets only when planning a new hit. Query native occupancy
// only for affordable candidates that could still win. Keep the subcell.
bool PullDestination(const State& s,const YR_BEventV1& e,PostHit::Point from,int budget,PostHit::Point& to) {
    static constexpr int directions[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    to=from;
    while (budget>=256) {
        const int dx=e.position.x-((to.x&~255)+128),dy=e.position.y-((to.y&~255)+128);
        if (!dx && !dy) break;
        const double length=std::hypot(double(dx),double(dy));
        double best=0,bestCost=0;
        auto chosen=to;
        bool tie=false;
        for (const auto& dir:directions) {
            const int x=dir[0],y=dir[1],dot=dx*x+dy*y;
            if (dot<=0) continue;
            const int square=x*x+y*y;
            const double cost=256.*square*length/dot;
            if (cost>budget) continue;
            const double score=double(dot)*dot/square;
            if (score<best || (score==best && cost<bestCost)) continue;
            auto next=to;
            next.x+=256*x;next.y+=256*y;
            YR_BShiftProbeV1 probe{};
            if (!ProbePost(s,e.target,e.data.hit_policy.victim,next,probe) || !probe.can_enter ||
                !PostHit::same(probe.from,from)) continue;
            if (best==score && cost==bestCost) {tie=true;continue;}
            chosen=next;best=score;bestCost=cost;tie=false;
            if ((x==0 && !dx) || (y==0 && !dy) || (square==2 && std::abs(dx)==std::abs(dy))) break;
        }
        // TARGET_TIMING has no simulation RNG draw. Refuse genuinely
        // ambiguous destinations instead of drawing on a client RNG.
        if (tie) return false;
        if (!best) break;
        to=chosen;
        budget-=int(bestCost);
    }
    return to.x!=from.x || to.y!=from.y;
}
void QueuePostShift(State& s,const YR_BEventV1& e,const PostHit::Rule& c,int index,PostHit::Point origin) {
    auto& b=s.postHit;
    const auto& ref=e.target;
    const auto owner=e.data.hit_policy.victim;
    const bool arc=c.range!=0;
    if (!b.move || !b.result || (!arc && (!c.pull || c.receive || !PostHit::valid(e.position))) ||
        ref.kind==YR_TECHNO_BUILDING || b.book.paths.contains(ref.id) || b.book.paths.size()>=PostHit::cap) return;
    YR_BShiftProbeV1 start{};
    if (!ProbePost(s,ref,owner,origin,start) || start.falling) return;
    const auto from=start.from;
    auto to=from;
    if (arc) {
        // The launch vector is opposite the victim's facing, not away
        // from the firer. Ground units retain their original subcell.
        const double turn=start.facing*(6.2831853071795864769/65536.);
        to.x-=int(c.range*std::sin(turn));to.y+=int(c.range*std::cos(turn));
        if (!PostHit::valid(to)) return;
        if (!start.airborne) {
            to.x=(to.x&~255)+(from.x&255);to.y=(to.y&~255)+(from.y&255);
        }
    } else if (!PullDestination(s,e,from,c.pull,to)) return;
    const double distance=std::hypot(double(to.x-from.x),double(to.y-from.y));
    if (!(distance>0)) return;
    const int frames=int(std::ceil(distance/(arc ? c.speed:c.rate)));
    if (arc && frames<2) return;
    YR_BShiftProbeV1 dest{};
    if (!ProbePost(s,ref,owner,to,dest) || !dest.can_enter || !PostHit::same(from,dest.from)) return;
    const int height=start.airborne ? start.height:0;
    const int64_t surface=dest.bridge && (start.airborne || from.z>=dest.deck) ? dest.deck:dest.ground;
    if (height<0 || height>8388608 || surface+height>8388608 || surface+height< -32768) return;
    to.z=int(surface+height);
    PostHit::Path p{{ref.id,ref.kind},{owner.slot,owner.id},index,int(arc),0,frames,e.tick,e.tick-1,height,from,to,from};
    if (b.valid(p)) b.book.path({p,ref});
}
void PostTiming(State& s,const YR_BEventV1& e) noexcept try {
    auto& b=s.postHit;
    if (b.rules.empty() || !s.strikeReady || !s.ops || !s.ops->asset || e.tick<0 || e.target.id<=0 ||
        !e.target.registration || !e.target.generation || unsigned(e.target.kind)>YR_TECHNO_BUILDING ||
        (b.book.generation && b.book.generation!=e.target.generation) ||
        e.instance<0 || !(e.instance&YR_B_TIMING_FACTS) || (e.instance&YR_B_TIMING_WARPING)) return;
    const int index=s.ops->asset(e.target.generation,YR_TYPE_WARHEAD,nullptr,e.type_index);
    const auto found=b.rules.find(index);
    if (found==b.rules.end()) return;
    const auto& c=found->second;
    if (e.kind!=(c.receive ? YR_B_AT_RECEIVE:YR_B_AT_DETONATION)) return;
    YR_BActorStateV1 live{};
    if (!AcceptEffect(s,e,index,c.filter,e.data.hit_policy.victim,live)) return;
    if (b.loadout && c.duration && s.runs.ready && (c.duration<0 || e.tick<=INT_MAX-c.duration)) {
        const int weapon=b.weapon(c);
        if (weapon>=0 && weapon==s.ops->asset(e.target.generation,YR_TYPE_WEAPON,c.weapon.c_str(),-1)) {
            PostHit::Tag t{};
            auto& m=t.row;
            t.actor=e.target;m.victim={t.actor.id,t.actor.kind};m.credit={-1,-1};
            m.warhead=index;m.weapon=weapon;m.start=e.tick;
            m.bySource=int(c.invoker);m.end=c.duration<0 ? -1:e.tick+c.duration;
            if (c.invoker && e.owner.generation==e.target.generation && e.owner.slot>=0 && e.owner.id>=0) {
                m.credit={e.owner.slot,e.owner.id};
                if (e.actor.registration && e.actor.id>0 && unsigned(e.actor.kind)<=YR_TECHNO_BUILDING) {
                    t.invoker=e.actor;m.invoker={e.actor.id,e.actor.kind};
                }
            }
            if (b.valid(m)) b.book.mark(t);
        }
    }
    if (c.range || c.pull) QueuePostShift(s,e,c,index,live.launcher.base.position);
} catch (...) {}
int32_t __cdecl PostDecision(void* user,const YR_BEventV1* event,YR_BReplyV1* out) noexcept try {
    if (!user || !event || event->struct_size<sizeof(*event) || event->tick<0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& b=s.postHit;
    auto& book=b.book;
    const auto& e=*event;
    if (!e.actor.registration || !e.actor.generation || e.actor.generation!=book.generation) return YR_B_PASS;
    const int id=e.actor.id;
    if (e.stage==YR_B_DEATH_LOADOUT) {
        if (!out || out->struct_size<sizeof(*out) || !b.loadout || !s.ops || !s.ops->asset) return YR_B_PASS;
        const auto it=book.marks.find(id);
        if (it==book.marks.end() || !PostHit::same(it->second.actor,e.actor)) return YR_B_PASS;
        const auto tag=it->second;
        book.dropMark(id);
        const auto& m=tag.row;
        if (e.tick<m.start || (m.end>=0 && e.tick>=m.end) || !b.valid(m)) return YR_B_PASS;
        const auto& c=b.rules.at(m.warhead);
        if (s.ops->asset(e.actor.generation,YR_TYPE_WEAPON,c.weapon.c_str(),-1)!=m.weapon) return YR_B_PASS;
        out->value=1;out->dx=m.weapon;out->owner={};out->target={};
        if (m.bySource && m.credit.slot>=0) {
            out->owner={m.credit.slot,m.credit.id,e.actor.generation};
            out->target=tag.invoker;
        }
        return YR_B_SET;
    }
    if ((e.stage!=YR_B_DISPLACE && e.stage!=YR_B_DISPLACE_RESULT) || book.paths.empty()) return YR_B_PASS;
    const auto it=book.paths.find(id);
    if (it==book.paths.end() || !PostHit::same(it->second.actor,e.actor)) return YR_B_PASS;
    auto& t=it->second;
    auto& p=t.row;
    auto& sample=t.proposal;
    auto cancel=[&]{book.dropPath(id);return YR_B_PASS;};
    if (!PostHit::belongs(p.owner,e.owner,e.actor.generation)) return cancel();
    if (e.stage==YR_B_DISPLACE_RESULT) {
        if (!sample.struct_size || e.tick!=sample.tick) return YR_B_PASS;
        if (e.original!=1 || !PostHit::same(e.position,sample.to) || p.age+1>=p.frames) return cancel();
        auto node=book.inactive.extract({p.last,id});
        if (node.empty()) return cancel();
        book.digest^=PostHit::Book::hash(p);
        p.current=e.position;p.last=e.tick;++p.age;
        book.digest^=PostHit::Book::hash(p);
        node.value().first=p.last;book.inactive.insert(std::move(node));
        sample={};--book.proposed;return YR_B_PASS;
    }
    if (!out || out->struct_size<sizeof(*out) || e.tick<=p.last) return YR_B_PASS;
    if (sample.struct_size) return sample.tick==e.tick ? YR_B_PASS:cancel();
    if (int64_t(e.tick)>int64_t(p.last)+2 || !PostHit::same(p.current,e.position)) return cancel();
    const auto& c=b.rules.at(p.warhead);
    const double dx=p.to.x-p.from.x,dy=p.to.y-p.from.y,d=std::hypot(dx,dy);
    const int speed=p.arc ? c.speed:c.rate;
    const double u=(std::min)(1.,(p.age+1.)*speed/d);
    const bool done=p.age+1==p.frames;
    auto to=p.to;
    if (!done) {
        to.x=int(std::llround(p.from.x+dx*u));
        to.y=int(std::llround(p.from.y+dy*u));
    }
    YR_BShiftProbeV1 probe{};
    if (!ProbePost(s,e.actor,e.owner,to,probe) || !PostHit::same(probe.from,p.current) ||
        (!probe.can_enter && !(p.arc && p.age && probe.falling))) return cancel();
    const int64_t surface=probe.bridge && (p.height || p.from.z>=probe.deck) ? probe.deck:probe.ground;
    double z=double(surface)+p.height;
    if (p.arc && !done) z=p.from.z+double(p.to.z-p.from.z)*u+c.slope*d*u*(1.-u);
    if (z< -32768 || z>8388608 || (p.arc && !done && z<=surface)) return cancel();
    to.z=int(std::llround(z));
    if (PostHit::same(to,p.current) || std::abs(to.x-p.current.x)>256 || std::abs(to.y-p.current.y)>256) return cancel();
    sample={sizeof(sample),e.tick,e.owner,p.current,to};++book.proposed;
    out->displace=&sample;out->value=p.arc ? YR_B_SHIFT_ARC:YR_B_SHIFT_STEP;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
