// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
#include "yrpp_a_actions_api.h"
#include <algorithm>
#include <cstddef>

namespace PhobosAI {
// AIBaseGrowth. One already-indexed candidate at a time. The host owns
// reachability, foundations, orders, roster events and the search cursor.
struct ExpansionReview {
    static bool wanted(const int32_t (&base)[3],const int32_t (&extra)[3],int difficulty,
                       int built,int making,int inbound,bool eligible) noexcept {
        if (!eligible || unsigned(difficulty)>=3 || built<0 || making<0 || inbound<0) return false;
        const int64_t goal=int64_t((std::max)(1,base[difficulty]))+(std::max)(0,extra[difficulty]);
        // Products handed to a Core must leave "making" before "inbound".
        return int64_t(built)+making+inbound<goal;
    }
    struct Budget {
        uint64_t generation{};
        int frame=-1,cheap{},heavy{};
        bool take(const YR_BaseRulesDataV1& rules,uint64_t world,int now,bool probe) noexcept {
            if (!world || now<0 || !(rules.present&YR_BASE_RULES_PLANNER) || rules.planner!=1 ||
                ((rules.present&YR_BASE_RULES_EXPAND) && rules.expand!=1)) return false;
            if (generation!=world || now!=frame) {
                generation=world;frame=now;cheap=256;
                heavy=(rules.present&YR_BASE_RULES_EXPANSION_BUDGET) ?
                    std::clamp(rules.expansion_budget,1,64):16;
            }
            if (!cheap || (probe && !heavy)) return false;
            --cheap;
            if (probe) --heavy;
            return true;
        }
    };
    enum class Start { Wait, Spare, Produce };
    struct Need {
        bool active,unresolved,project,route,basicTypes,producer,buildable;
        bool spareIdle,singleTeamDeploy,sparePending;
        int balance,vehicle,power,refinery;
    };
    // Pending means a busy spare, recruitment, queue or a paid vehicle.
    // Exhaustion of a single frame's search budget is never a failed plot.
    static Start prepare(const Need& n) noexcept {
        if (!n.active || !n.unresolved || n.project || !n.route || !n.basicTypes)
            return Start::Wait;
        if (n.spareIdle || n.singleTeamDeploy) return Start::Spare;
        if (n.sparePending || !n.producer || !n.buildable || n.vehicle<0 ||
            n.power<0 || n.refinery<0 || int64_t(n.vehicle)+n.power+n.refinery>n.balance)
            return Start::Wait;
        return Start::Produce;
    }
    struct Plot {
        int cursor;
        bool reachable,deployable,separatePower,separateRefinery,separateWork,ore,forward,recovered;
    };
    enum class Site { Continue, UseLocal, Verified };
    static Site review(Plot p) noexcept {
        if (p.recovered) return Site::UseLocal;
        if (p.cursor<0 || !p.reachable || !p.deployable || !p.separatePower ||
            !p.separateRefinery || !p.separateWork || (!p.ore && !p.forward && p.cursor<512))
            return Site::Continue;
        return Site::Verified;
    }
    struct Reservation {
        YR_TechnoRefV1 unit;
        int owner,type;
        uint64_t job;
        YR_WorldCellV1 where;
        bool matches(const Reservation& live) const noexcept {
            return job && job==live.job && owner>0 && owner==live.owner && type>=0 && type==live.type &&
                unit.generation && unit.generation==live.unit.generation && unit.id>0 && unit.id==live.unit.id &&
                unit.registration && unit.registration==live.unit.registration &&
                unit.kind==YR_TECHNO_UNIT && live.unit.kind==unit.kind && where.x>=0 && where.y>=0 &&
                where.x==live.where.x && where.y==live.where.y && !where.layer && !live.where.layer;
        }
    };
    // Arm only after a verified move to that exact cell (or on arrival).
    // Never cancel through duration=0: that call has no expected job ID.
    static int arm(const YR_ActionsV1* api,uint64_t token,Reservation saved,Reservation live,
                   Site site,bool authorizedMove,const YR_ExpansionPlanV1& limits) noexcept {
        if (!api || api->struct_size<offsetof(YR_ActionsV1,plan_deploy)+sizeof(api->plan_deploy) ||
            !api->plan_deploy || !token || limits.struct_size<sizeof(limits) ||
            limits.stall<150 || limits.stall>18000 || !authorizedMove ||
            site!=Site::Verified || !saved.matches(live)) return YR_SIM_DENIED;
        return api->plan_deploy(token,&saved.unit,saved.owner,saved.type,saved.where,unsigned(limits.stall));
    }
    enum class Progress { Ignore, Wait, Release, Expired, FollowUp };
    static Progress observe(int now,int last,int stall,bool sameJob,bool sameOwner,bool live,
                            bool inTransit,bool established,bool ready) noexcept {
        if (!sameJob) return Progress::Ignore;
        if (!sameOwner || !live || last<0 || now<last) return Progress::Release;
        if (established) return ready ? Progress::FollowUp:Progress::Wait;
        if (inTransit) return Progress::Wait;
        return now-last>stall ? Progress::Expired:Progress::Wait;
    }
    enum class Local { Wait, Power, Refinery, Defense, Work };
    // Each response is local to the newly placed yard. Existing or
    // reserved inputs have already been excluded by the caller's index.
    static Local next(int anchor,int observed,bool ready,bool power,bool ore,bool refinery,
                      bool directDefense,bool work) noexcept {
        if (anchor<=0 || anchor!=observed || !ready) return Local::Wait;
        if (power) return Local::Power;
        if (ore && refinery) return Local::Refinery;
        if (directDefense) return Local::Defense;
        return work ? Local::Work:Local::Wait;
    }
};
}
