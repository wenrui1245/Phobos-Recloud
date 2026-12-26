// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Hooks.Others.cpp (engineers, area guard, extra targeting)
// and Hooks.Misc.cpp (jumpjet focus). No object handles survive the query.
State::SearchPolicy::Timing ScanTiming(const Rules& c,State::SearchPolicy::Timing p) {
    auto read=[&](const char* name,int& n){n=c.number(name,n,0,INT_MAX/2-2);};
    read("AINormalTargetingDelay",p.delay[0][0]);
    read("PlayerNormalTargetingDelay",p.delay[0][1]);
    read("AIGuardAreaTargetingDelay",p.delay[1][0]);
    read("PlayerGuardAreaTargetingDelay",p.delay[1][1]);
    read("AIAttackMoveTargetingDelay",p.delay[2][0]);
    read("PlayerAttackMoveTargetingDelay",p.delay[2][1]);
    p.spread=c.flag("DistributeTargetingFrame",p.spread);
    return p;
}

int32_t __cdecl ScanEvent(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->type_index<0 || unsigned(e->actor.kind)>YR_TECHNO_BUILDING ||
        !e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
        (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto& clocks=s.search.clocks;
    const auto it=clocks.find(uint64_t(e->type_index)*4+e->actor.kind);
    if (it==clocks.end()) return YR_B_PASS;
    const auto& t=it->second;
    if (e->stage==YR_B_SCAN_INITIAL && s.initialScan) {
        if (t.spread<0 || unsigned(e->data.scan.human)>1) return YR_B_PASS;
        // Mix creates RandomFactor even for excluded players. Mode 2
        // consumes the host draw without moving the native timer.
        out->value=t.spread && (!s.search.aiOnly || !e->data.scan.human) ? 1:2;
    } else if (e->stage==YR_B_SCAN_DELAY && s.scanDelay) {
        const auto& q=e->data.cycle;
        if (q.human>1 || q.area>1 || q.attack_move>1 || unsigned(q.jitter)>2) return YR_B_PASS;
        int delay=t.delay[q.attack_move ? 2 : q.area ? 1 : 0][q.human];
        if (delay<0 && q.attack_move && q.area) delay=q.normal_delay;
        if (delay<0 || delay>INT_MAX/2-q.jitter) return YR_B_PASS;
        out->value=delay+q.jitter;
    } else return YR_B_PASS;
    return YR_B_SET;
}

void BindSearch(State::SearchPolicy& s,const Rules& c,const Rules& general,int kind,int index) {
    if (!s.bound) {
        s.defaults=ScanTiming(general,{});
        s.aiOnly=general.flag("DistributeTargetingFrame.AIOnly",1)!=0;
        s.follow=general.flag("FollowTargetSelf",0)!=0;
        s.extra=general.flag("ExtraTargeting",0)!=0;
        s.pursuit[0]=general.flag("AIGuardModePursuit",1)!=0;
        s.pursuit[1]=general.flag("PlayerGuardModePursuit",1)!=0;
        s.stationary[0]=general.real("AIGuardStationaryStray",-1.,-1.,65536.);
        s.stationary[1]=general.real("PlayerGuardStationaryStray",-1.,-1.,65536.);
        s.bound=true;
    }
    State::SearchPolicy::Type t;
    t.engineer=c.flag("Engineer.CanAutoFire",0)!=0;
    t.rescan=s.extra && !c.flag("ExtraTargeting.Excluded",0);
    if (kind!=YR_TECHNO_BUILDING) {
        const auto distance=[&](const char* key,double fallback=-1.) {
            const double d=c.real(key,fallback,-1.,65536.);
            return d<0 ? -1 : int(std::nearbyint(d*256.));
        };
        t.pursuit[0]=c.flag("AIGuardModePursuit",s.pursuit[0])!=0;
        t.pursuit[1]=c.flag("PlayerGuardModePursuit",s.pursuit[1])!=0;
        t.stray[0]=distance("AIGuardModeStray");
        t.stray[1]=distance("PlayerGuardModeStray");
        t.stationary[0]=distance("AIGuardStationaryStray",s.stationary[0]);
        t.stationary[1]=distance("PlayerGuardStationaryStray",s.stationary[1]);
    }
    const uint64_t key=uint64_t(index)*4+kind;
    const unsigned route=(c.flag("AttackMove.Follow",0) ? 1u : 0u) |
        (c.flag("AttackMove.Follow.IfMindControlIsFull",0) ? 2u : 0u) |
        (c.flag("AttackMove.Follow.IncludeAir",0) ? 4u : 0u);
    if (kind!=YR_TECHNO_BUILDING && (route&3)) s.routeTypes.insert_or_assign(key,route);
    else s.routeTypes.erase(key);
    const auto clock=ScanTiming(c,s.defaults);
    if (clock.spread>=0 || clock.delay[0][0]>=0 || clock.delay[0][1]>=0 ||
        clock.delay[1][0]>=0 || clock.delay[1][1]>=0 || clock.delay[2][0]>=0 || clock.delay[2][1]>=0)
        s.clocks.insert_or_assign(key,clock);
    else s.clocks.erase(key);
    if (s.follow || t.engineer || t.rescan || !t.pursuit[0] || !t.pursuit[1] ||
        t.stray[0]>=0 || t.stray[1]>=0 || t.stationary[0]>=0 || t.stationary[1]>=0)
        s.types.insert_or_assign(key,t);
    else s.types.erase(key);
}

bool SearchDecision(const State::SearchPolicy& s,const YR_BEventV1& e,YR_BReplyV1& out) {
    if (s.types.empty() || e.type_index<0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING) return false;
    switch (e.kind) {
    case YR_B_POLICY_ENGINEER: case YR_B_POLICY_RESCAN: case YR_B_POLICY_FOLLOW_SELF:
    case YR_B_POLICY_PURSUIT: case YR_B_POLICY_STRAY: break;
    default: return false;
    }
    const auto& q=e.data.order_policy;
    if (unsigned(q.human)>1) return false;
    const auto found=s.types.find(uint64_t(e.type_index)*4+e.actor.kind);
    if (found==s.types.end()) return false;
    const auto& t=found->second;
    if (e.kind==YR_B_POLICY_ENGINEER) {
        if (!t.engineer) return false;
    } else if (e.kind==YR_B_POLICY_RESCAN) {
        // The host already checked opportunity fire, attack move, owner,
        // planner and immobilisation. Never bypass its skipped-reason gate.
        if (!q.human || !t.rescan || q.context<YR_B_SCAN_STOP || q.context>YR_B_SCAN_LOST ||
            (e.owner.generation && e.owner.generation!=e.actor.generation) ||
            (q.context==YR_B_SCAN_SITE_LOST && e.actor.kind!=YR_TECHNO_BUILDING)) return false;
    } else {
        if (e.actor.kind==YR_TECHNO_BUILDING) return false;
        if (e.target.registration && (e.target.generation!=e.actor.generation ||
            e.target.id<=0 || unsigned(e.target.kind)>YR_TECHNO_BUILDING)) return false;
        const bool mobile=e.target.registration && e.target.kind!=YR_TECHNO_BUILDING;
        if (e.kind==YR_B_POLICY_FOLLOW_SELF) {
            // GuardPoint checks the carrier, locomotor class and legal cell.
            if (!mobile || !s.follow) return false;
        } else if (e.kind==YR_B_POLICY_PURSUIT) {
            if (t.pursuit[q.human] || (!q.firing && !q.navigating)) return false;
            out.value=0;
            return true;
        } else {
            if (!e.target.registration && q.focus_kind<0) return false;
            const int fixed=t.stationary[q.human];
            const int range=!mobile && fixed>=0 ? fixed : t.stray[q.human];
            if (range<0) return false;
            out.value=range;
            return true;
        }
    }
    out.value=1;
    return true;
}
