// SPDX-License-Identifier: GPL-3.0-or-later
// Mix CaptureManager/Body, Techno/Hooks.Misc and Foot/Body.
void BindControl(State& s,const Rules& c,const Rules& g,int kind,int index) {
    const auto key=uint64_t(index)*4+kind;
    if (c.flag("Convert.ResetMindControl",g.flag("Convert.ResetMindControl",0)))
        s.resetControl.insert(key);
    else s.resetControl.erase(key);
    if (!s.controlBudget) return;
    const bool weighted=!c.flag("MindControl.IgnoreSize",g.flag("MindControl.IgnoreSize",1));
    const bool replace=c.flag("MultiMindControl.ReleaseVictim",g.flag("MultiMindControl.ReleaseVictim",0))!=0;
    if (weighted || replace) s.capacities.insert_or_assign(c.section,State::Capacity{weighted,replace});
    else s.capacities.erase(c.section);
    s.weightedControl|=weighted;
    const int n=c.number("MindControlSize",1,INT_MIN,INT_MAX);
    if (n!=1) s.mindSizes.insert_or_assign(key,n);
    else s.mindSizes.erase(key);
}
bool ControlSame(const YR_TechnoRefV1& a,const YR_TechnoRefV1& b) {
    return a.id==b.id && a.kind==b.kind && a.generation==b.generation && a.registration==b.registration;
}
void UpdateControl(State& s,const YR_BEventV1& e) {
    auto& book=s.control;
    if (!s.controlChange || !e.target.registration || !e.actor.registration ||
        e.target.generation!=e.actor.generation || e.actor.id<=0 || e.target.id<=0 ||
        e.actor.id==e.target.id || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
        unsigned(e.target.kind)>YR_TECHNO_BUILDING || !book.accepts(e.actor.generation)) return;
    const auto id=e.target.id;
    const auto it=book.links.find(id);
    if (e.kind==YR_B_CONTROL_UNLINK || e.kind==YR_B_CONTROL_LOST) {
        if (it!=book.links.end() && ControlSame(e.actor,it->second.holder) &&
            ControlSame(e.target,it->second.subject)) book.erase(id);
        return;
    }
    if (e.kind!=YR_B_CONTROL_LINK && e.kind!=YR_B_CONTROL_MOVE) return;
    const auto& c=e.data.control;
    const auto h=c.original_owner;
    if (h.generation!=e.target.generation || h.id<0 || h.slot<0 || e.tick<0) return;
    // A replayed LINK for the same live pair cannot start a new delay.
    // A genuine recapture follows UNLINK/LOST, or has new registrations.
    if (e.kind==YR_B_CONTROL_LINK && it!=book.links.end() &&
        ControlSame(e.target,it->second.subject) && ControlSame(e.actor,it->second.holder)) return;
    int until=0;
    if (e.kind==YR_B_CONTROL_MOVE) {
        const auto& previous=c.previous;
        if (!previous.registration || previous.generation!=e.actor.generation || previous.id<=0 ||
            previous.id==id || unsigned(previous.kind)>YR_TECHNO_BUILDING) return;
        if (it!=book.links.end()) {
            const auto& prior=it->second;
            if (!ControlSame(previous,prior.holder) || !ControlSame(e.target,prior.subject) ||
                h.id!=prior.origin.id || h.slot!=prior.origin.slot) return;
            until=prior.until;
        }
    } else if (!s.delays.empty() && s.ops && e.type_index>=0) {
        const auto delay=s.delays.find(s.ops->asset(h.generation,YR_TYPE_WARHEAD,nullptr,e.type_index));
        if (delay!=s.delays.end()) until=e.tick+std::min(INT_MAX-e.tick,delay->second);
    }
    if (!s.weightedControl && !until) {book.erase(id);return;}
    book.put({e.target,e.actor,{h.generation,h.slot,h.id},until});
}
int MindSize(const State& s,int kind,int index) {
    if (unsigned(kind)>YR_TECHNO_BUILDING || index<0) return -1;
    const auto it=s.mindSizes.find(uint64_t(index)*4+kind);
    return it==s.mindSizes.end() ? 1:it->second;
}
int32_t ControlCost(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) {
    const auto& c=e.data.control;
    if (!s.controlBudget || !c.next_name || c.infinite || c.capacity<=1 || c.count<0 ||
        e.kind<YR_B_BUDGET_FULL || e.kind>YR_B_BUDGET_TRANSFER || !s.reader || !s.reader->read)
        return YR_B_PASS;
    const auto it=s.capacities.find(c.next_name);
    if (it==s.capacities.end()) return YR_B_PASS;
    const auto& spec=it->second;
    const bool full=e.kind==YR_B_BUDGET_FULL;
    if (!full && (!e.target.registration || e.target.generation!=e.actor.generation ||
        e.target.id<=0 || e.target.id==e.actor.id || unsigned(e.target.kind)>YR_TECHNO_BUILDING || e.type_index<0))
        return YR_B_PASS;
    int total=c.count,price=1;
    if (spec.weighted) {
        price=full ? 1 : MindSize(s,e.target.kind,e.type_index);
        if (price<1) return YR_B_PASS;
        int count=0;
        total=0;
        // A type conversion can change a captive's cost without a LINK
        // event. Only at a budget query, read the holder's indexed links,
        // never the world. Incomplete snapshots cannot authorize eviction.
        const auto& b=s.control;
        for (auto row=b.subjects.lower_bound({e.actor.id,0});
             row!=b.subjects.end() && row->first==e.actor.id;++row) {
            if (count>=c.count) return YR_B_PASS;
            const auto found=b.links.find(row->second);
            if (found==b.links.end() || !ControlSame(found->second.holder,e.actor)) return YR_B_PASS;
            const auto& subject=found->second.subject;
            YR_TechnoSnapshotV1 now{};
            if (s.reader->read(&subject,YR_TECHNO_ANY_TYPE,&now)!=YR_TECHNO_OK) return YR_B_PASS;
            const int n=MindSize(s,subject.kind,now.type_index);
            if (n<1 || n>INT_MAX-total) return YR_B_PASS;
            total+=n;++count;
        }
        if (count!=c.count) return YR_B_PASS;
    }
    out.dx=total;out.dy=price;
    out.value=spec.replace && !full && e.kind!=YR_B_BUDGET_TRANSFER ? 2:1;
    return YR_B_SET;
}
int32_t __cdecl ControlEvent(void* user,const YR_BEventV1* ev,YR_BReplyV1* out) noexcept try {
    if (!user || !ev || ev->struct_size<sizeof(*ev)) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    const auto& e=*ev;
    if (e.stage==YR_B_CONTROL_CHANGE) {UpdateControl(s,e);return YR_B_PASS;}
    if (!out || out->struct_size<sizeof(*out) || !e.actor.registration || !e.actor.generation ||
        e.actor.id<=0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    if (e.stage==YR_B_CONTROL_BUDGET) return ControlCost(s,e,*out);
    if (e.stage!=YR_B_CONTROL_RULE || !s.controlRule) return YR_B_PASS;
    const auto& c=e.data.control;
    if (e.kind==YR_B_CONTROL_RESET) {
        if (unsigned(e.actor.kind)>YR_TECHNO_AIRCRAFT || e.instance<0 || e.type_index<0 ||
            e.type_index==e.instance || c.next_capacity<0 || c.count<0 ||
            unsigned(c.next_infinite)>1 || unsigned(c.infinite)>1) return YR_B_PASS;
        // Mix reads the pre-conversion type. The host drops the excess
        // tail and retains the permitted prefix after validating links.
        if (c.capacity>0 && !s.resetControl.contains(uint64_t(e.instance)*4+e.actor.kind)) return YR_B_PASS;
        if (c.capacity<=0 && (c.next_capacity<=0 || c.count)) return YR_B_PASS;
        out->value=1;
        return YR_B_SET;
    }
    if ((e.kind!=YR_B_CONTROL_ACQUIRE && e.kind!=YR_B_CONTROL_RETURN_FIRE) ||
        c.berserk || !e.target.registration || e.tick<0 || e.owner.generation!=e.actor.generation ||
        e.target.generation!=e.actor.generation) return YR_B_PASS;
    const auto it=s.control.links.find(e.target.id);
    if (it==s.control.links.end()) return YR_B_PASS;
    const auto& l=it->second;
    // Current SDK cannot query diplomacy with the *former* owner. Match
    // only that exact owner rather than testing against the new owner.
    if (l.until<=e.tick || !ControlSame(l.subject,e.target) || !ControlSame(l.holder,c.previous) ||
        l.origin.id!=e.owner.id || l.origin.slot!=e.owner.slot) return YR_B_PASS;
    out->value=0;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
