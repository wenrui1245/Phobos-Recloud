// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <cstddef>

namespace PhobosAI {
// X096/X159. Only a validated automatic AI plan may enter this review.
// The caller must supply a fresh owner key and exact node count. No
// pointers to the roster, producer or factory survive the call.
struct DefenseReview {
    struct Input {
        YR_BHouseV1 owner;
        int frame,count;
        bool generated,enabled,freeLane,poweredYard;
    };
    struct Candidate {
        YR_BHouseV1 owner{};
        int ordinal=-1,type=-1,x{},y{},attempts{};
    };
    enum class Result { None, Deferred, CandidateReady };
    struct Cursor {uint64_t generation{};int id{},next{},last=-1;};
    Cursor byHouse[32]{};
    uint64_t generation{};
    int frame=-1,steps{},starts{};

    // FactoryInfo returns adjusted cost. Production::price is the base
    // price, so comparing it with the AI balance would reject discounts.
    static bool affordable(const YR_BFactoryV1& f,int credits) noexcept {
        return f.struct_size>=sizeof(f) && f.can_build>0 && f.cost>=0 && f.cost<=credits &&
            !f.present && !f.current_id && !f.pending && !f.outstanding && !f.suspended && !f.finished && !f.progress;
    }
    template<class CanRebuild>
    Result review(const YR_BOperationsV1* api,const Input& in,CanRebuild rebuild,Candidate& out) noexcept {
        out={}; // No reusable proposal on skip, deferral or stale input.
        const auto h=in.owner;
        if (!in.enabled || !in.generated || !in.freeLane || !in.poweredYard ||
            !h.generation || h.id<=0 || unsigned(h.slot)>=32 || in.frame<0 || in.count<=0 ||
            ((unsigned(in.frame)+unsigned(h.slot))&7u) || !api ||
            api->struct_size<offsetof(YR_BOperationsV1,factory)+sizeof(api->factory) ||
            !api->production || !api->factory) return Result::None;
        auto& c=byHouse[h.slot];
        if (c.generation!=h.generation || c.id!=h.id || in.frame<c.last)
            c={h.generation,h.id,0,-1};
        if (c.last==in.frame) return Result::None;
        c.last=in.frame;
        if (generation!=h.generation || frame!=in.frame) {
            generation=h.generation;frame=in.frame;steps=32;starts=2;
        }
        if (!starts || !steps) return Result::Deferred;
        // PREPARED exposes one node ordinal. Stop at the first eligible
        // node. The final exact read is charged to both budgets. Never
        // rescan a short list or advance past a budget-limited proposal.
        const int limit=in.count<16 ? in.count:16;
        for (int n=0;n<limit && steps;n++) {
            if (c.next>=in.count) c.next=0;
            const int ordinal=c.next++;
            --steps;
            YR_BProductionV1 q{sizeof(q),YR_B_AI_PREPARED,h,YR_TECHNO_BUILDING,ordinal};
            YR_BProductionStateV1 p{sizeof(p)};
            if (api->production(0,&q,&p)!=1 || p.struct_size<sizeof(p) || p.nodes!=in.count) {
                c.next=0;return Result::Deferred;
            }
            if (p.current_id==-2) {c.next=0;return Result::None;}
            if (p.result!=1 || p.current_id<0 || p.attempts<0 || unsigned(p.placed)>1 ||
                p.x<0 || p.y<0 || !(p.x || p.y) || (p.placed && !rebuild(p.current_id))) continue;
            if (!steps || n==15) {c.next=ordinal;return Result::Deferred;}
            --starts;
            const YR_BProductionV1 query{sizeof(query),YR_B_AI_QUERY,h,YR_TECHNO_BUILDING,
                p.current_id,p.x,p.y};
            YR_BFactoryV1 factory{sizeof(factory)};
            if (api->factory(&query,nullptr,YR_B_SHARED,-1,YR_B_TEST_BUILD|YR_B_TEST_SITE,&factory)!=1 ||
                !affordable(factory,p.credits) || factory.legal!=1) return Result::Deferred;
            // A factory lookup tests price and placement, not node identity.
            // Re-read the original ordinal, never look up a sibling by type.
            --steps;
            YR_BProductionStateV1 current{sizeof(current)};
            if (api->production(0,&q,&current)!=1 || current.struct_size<sizeof(current) ||
                current.nodes!=in.count || current.result!=1 || current.current_id!=p.current_id ||
                current.x!=p.x || current.y!=p.y || current.placed!=p.placed ||
                current.attempts!=p.attempts || current.credits<factory.cost) {
                c.next=0;return Result::Deferred;
            }
            // A proposal is not a production order. Host must atomically
            // recheck the exact node, route, prerequisites, reserve power,
            // occupancy and yard before accepting an independent start.
            out={h,ordinal,p.current_id,p.x,p.y,p.attempts};
            return Result::CandidateReady;
        }
        return Result::None;
    }
};
}
