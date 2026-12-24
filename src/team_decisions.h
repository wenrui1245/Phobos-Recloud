// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cmath>

namespace PhobosTeams {
struct Patrol {
    int32_t mask,list,mode;
    bool allies,attackable;
};
// Script 16: only the documented low fourteen bits are meaningful. Reject
// unknown encodings rather than treating them as an empty target set.
inline bool DecodePatrol(int32_t arg,Patrol& out) noexcept {
    if (arg>=0) return false;
    const uint32_t bits=0u-uint32_t(arg);
    const int32_t id=bits&255,mode=(bits>>8)&7;
    const bool list=(bits&4096)!=0;
    if (bits>16383 || mode>4 || (!list && (id<1 || id>40))) return false;
    out={list ? -1:id,list ? id:-1,mode,(bits&2048)!=0,(bits&8192)!=0};
    return true;
}
enum class Pick { Unavailable, Empty, Found };
template<class Resolve>
int PatrolCell(int32_t arg,Resolve resolve,int32_t& x,int32_t& y) noexcept {
    Patrol p{};
    if (!DecodePatrol(arg,p)) return 0;
    int32_t dx=-1,dy=-1;
    const auto result=resolve(p,dx,dy);
    if (result==Pick::Empty) return 2; // native clears attacks, keeps destinations
    if (result!=Pick::Found || dx<0 || dy<0 || (!dx && !dy)) return 0;
    x=dx;y=dy;
    return 1;
}

// The host supplies occupied slots, not unique objects: each registered
// footprint/foundation cell can contribute three. A negative result means
// unknown. Ask for an expansion only if the base circle is saturated.
constexpr int OccupancyThreshold(int radius) noexcept {
    if (radius<=0 || radius>12*256) return -1;
    const int cells=radius*radius/32768;
    return cells ? 3*cells:3;
}
template<class Occupancy>
bool CloseEnough(bool enabled,bool moving,bool cellTarget,int stray,int distance,
                 Occupancy occupied) noexcept {
    if (!enabled || (moving && !cellTarget) || distance<=stray) return false;
    const int base=OccupancyThreshold(stray),extended=OccupancyThreshold(distance);
    return base>0 && extended>0 && occupied(stray)>=base && occupied(distance)>=extended;
}

struct Candidate {
    int32_t first,second,preparing,maximum,coolUntil,frame;
    bool busyFirst,busySecond;
};
constexpr bool Admit(const Candidate& c) noexcept {
    if (c.frame<0 || c.maximum< -1 || c.preparing<0 || c.first< -1 || c.second< -1 ||
        c.coolUntil>c.frame || (c.first>=0 && c.busyFirst) ||
        (c.second>=0 && c.busySecond)) return false;
    const int needed=int(c.first>=0)+int(c.second>=0);
    const int limit=c.maximum<0 ? needed:c.maximum; // -1 = omitted, clamp explicit negatives on parse
    return needed && limit>=needed && c.preparing<=limit-needed;
}
// Fold directly into the host's existing candidate pass. Preserve the
// exact signed priority order, including negative priorities and INT_MIN.
struct Tier {
    bool valid{},special{};
    int32_t priority{};
    enum Result { Skip, Append, Replace };
    Result consider(int32_t rank,double native,int32_t adjusted) noexcept {
        if (!std::isfinite(native) || native<1 || native>INT32_MAX || adjusted<=0 ||
            (valid && rank<priority)) return Skip;
        const bool overrideWeight=int32_t(native)==5000;
        if (valid && rank==priority && special && !overrideWeight) return Skip;
        const bool replace=valid && (rank>priority || (overrideWeight && !special));
        valid=true;priority=rank;special=overrideWeight;
        return replace ? Replace:Append;
    }
};
struct Preparation {
    int32_t origin,created,frame,timeout,total,required;
    bool launched,full,forced,dirty,cancelling;
};
enum class Update { Native, Wait, Release };
constexpr Update Timeout(const Preparation& p,int releasedThisFrame) noexcept {
    if (p.origin<0 || p.created<0 || p.frame<p.created || p.total<0 || p.required<=0 ||
        p.launched || p.full || p.forced || p.total>=p.required || releasedThisFrame<0)
        return Update::Native;
    if (!p.cancelling && ((p.dirty && p.total) || p.timeout<=0 || p.frame-p.created<p.timeout))
        return Update::Native;
    return p.total && releasedThisFrame>=4 ? Update::Wait:Update::Release;
}
constexpr int CoolUntil(int now) noexcept {
    return now>INT32_MAX-300 ? INT32_MAX:now+300;
}

constexpr bool ReviewAction(int action,int argument,int listSize,int selected) noexcept {
    if (!action) return argument>=1 && argument<=11 && argument!=8;
    if (action<10000 || action>10017) return false;
    switch (action) {
    case 10004:case 10009:
        return argument>=0 && selected>=0 && selected<listSize;
    case 10002:case 10003:case 10007:case 10008:case 10012:case 10013:case 10016:case 10017:
        return argument>=0 && listSize>0;
    default:return true;
    }
}
struct Exchange {
    double reward,loss,travel,dps,health;
    bool known,eligible,inRange;
    double score(double risk) const noexcept { return reward-risk*loss-travel; }
    bool usable() const noexcept {
        return known && reward>=0 && loss>=0 && travel>=0 && dps>=0 && health>0 &&
            std::isfinite(dps) && std::isfinite(health);
    }
};
enum class Choice { Keep, Switch, Hold, Stale };
inline Choice Review(const Exchange& current,const Exchange* alternative,
                     double cost,double risk,double improvement,int elapsed,int hold,
                     double targetMoved,double leaderMoved) noexcept {
    if (!(targetMoved>=0 && targetMoved<=512 && leaderMoved>=0 && leaderMoved<=512))
        return Choice::Stale;
    if (!current.usable() || !(risk>=0 && improvement>=0 && cost>=0) ||
        !std::isfinite(cost) || !std::isfinite(improvement) || hold<0 || elapsed<0) return Choice::Keep;
    const double old=current.score(risk);
    if (!std::isfinite(old)) return Choice::Keep;
    const bool hard=!current.eligible || current.dps<=0;
    if (alternative && alternative->eligible && alternative->usable()) {
        const double best=alternative->score(risk);
        const double margin=improvement*(std::abs(old)>cost*0.1 ? std::abs(old):cost*0.1);
        const bool finishing=current.inRange && current.health<=current.dps*30;
        if (std::isfinite(best) && best>0 && best>old &&
            (hard || (elapsed>=hold && !finishing && best>old+margin))) return Choice::Switch;
    }
    return !hard && !current.inRange && risk*current.loss>current.reward ? Choice::Hold:Choice::Keep;
}
}
