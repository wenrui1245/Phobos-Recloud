// SPDX-License-Identifier: GPL-3.0-or-later
#include "map_actions_api.h"
#include "team_orders_api.h"
#include "team_load_api.h"

static void CheckTeamScripts(const PhobosTeamOrdersV1* orders, const PhobosTeamLoadV1* load,
    const PhobosMapActionsV1* actions, void (*verify)(bool,const char*))
{
    verify(orders && orders->semantics == 1 && orders->struct_size == sizeof(*orders) && orders->step &&
        load && load->semantics == 1 && load->struct_size == sizeof(*load) && load->step &&
        actions && actions->semantics == 1 && actions->struct_size == sizeof(*actions) &&
        actions->action && actions->can_pack,"team and map service negotiation");
    struct Probe { int scans{}, issued{}; } p;
    const PH_OrderOpsV1 roster{&p,
        [](void* ctx, int32_t reset, PH_OrderMemberV1* out) -> int32_t {
            if (!reset) return 0;
            ++static_cast<Probe*>(ctx)->scans;
            *out = {};
            out->leadership = 1;
            out->initiated = 1;
            return 1;
        },
        [](void* ctx, int32_t order) {
            if (order == PH_ORDER_AREA) ++static_cast<Probe*>(ctx)->issued;
        }};
    int32_t delay;
    verify(!orders->step(&roster,10100,2,1,0,&delay) && delay == 30 && p.issued == 1,
        "10100 patrol issued on entry");
    verify(!orders->step(&roster,10100,2,0,15,&delay) && delay == -1 &&
        orders->step(&roster,10100,2,0,0,&delay) && p.scans == 1,"10100 no repeated scan");
    verify(orders->step(&roster,10102,-1,1,0,&delay) && p.scans == 1,"10102 negative duration skips");
    const PH_LoadOpsV1 empty{nullptr,
        [](void*, PH_LoadCarrierV1*) -> int32_t { return 0; },
        [](void*, PH_LoadRiderV1*) -> int32_t { return 0; }, nullptr, [](void*) {}};
    verify(load->step(&empty) && !load->step(nullptr),"10103 empty team and invalid host");
    verify(actions->can_pack(1,1,0) && !actions->can_pack(1,1,1) && !actions->can_pack(1,0,0) &&
        actions->can_pack(0,0,0),"511 yard policy");
    struct Boarding {
        int carriers{},riders{},requests{},orders{},airborne{},entering{},answer=YR_BOARD_NATIVE;
    } seat;
    PH_LoadOpsV1 pairs{&seat,
        [](void* ctx,PH_LoadCarrierV1* out)->int32_t {
            auto& s=*static_cast<Boarding*>(ctx);
            if (s.carriers++) return 0;
            *out={2.,2,s.airborne};return 1;
        },
        [](void* ctx,PH_LoadRiderV1* out)->int32_t {
            auto& s=*static_cast<Boarding*>(ctx);
            switch (++s.riders) {
            case 1: *out={3.,0,0};return 1;
            case 2: *out={1.,0,1};return 1;
            case 3: *out={2.,s.entering,0};return 1;
            case 4: *out={1.,0,0};return !s.entering;
            default: return 0;
            }
        },
        [](void* ctx)->int32_t {
            auto& s=*static_cast<Boarding*>(ctx);
            return ++s.requests==1 ? s.answer : YR_BOARD_NATIVE;
        },
        [](void* ctx){++static_cast<Boarding*>(ctx)->orders;}};
    seat.airborne=1;seat.answer=YR_BOARD_PENDING;
    verify(!load->step(&pairs) && seat.requests==1 && seat.riders==3 && !seat.orders,
           "10103 size and aircraft first, pending ends the entire cursor");
    seat={};seat.answer=YR_BOARD_DECLINED;
    verify(!load->step(&pairs) && seat.requests==2 && seat.riders==4 && seat.orders==1,
           "10103 denied pair cannot consume the next seat");
    seat={};seat.entering=1;
    verify(!load->step(&pairs) && !seat.requests && !seat.orders,"10103 no duplicate Enter");
    pairs.boarding=nullptr;
    seat={};seat.airborne=1;
    verify(!load->step(&pairs) && seat.riders==3 && !seat.orders,"10103 native waits for landing");
    seat={};
    verify(!load->step(&pairs) && seat.riders==3 && seat.orders==1,"10103 standalone enters once");
    // Rewind riders per carrier. A pending request may have unlinked both
    // objects. No old cursor may be read after that callback.
    struct Pair {
        int carrier{}, rider{}, requests{}, orders{}, held{}, touched{};
        bool interrupted{};
    } pair;
    const PH_LoadOpsV1 convoy{&pair,
        [](void* ctx,PH_LoadCarrierV1* out)->int32_t {
            auto& s=*static_cast<Pair*>(ctx);
            if (s.interrupted) {++s.touched;return 0;}
            if (++s.carrier>2) return 0;
            s.rider=0;*out={2.,2,s.carrier==2};return 1;
        },
        [](void* ctx,PH_LoadRiderV1* out)->int32_t {
            auto& s=*static_cast<Pair*>(ctx);
            if (s.interrupted) {++s.touched;return 0;}
            if (++s.rider>1) return 0;
            *out={1.,s.held,0};return 1;
        },
        [](void* ctx)->int32_t {
            auto& s=*static_cast<Pair*>(ctx);
            ++s.requests;
            if (s.carrier==1) return YR_BOARD_DECLINED;
            s.interrupted=true;
            return YR_BOARD_PENDING;
        },
        [](void* ctx) {++static_cast<Pair*>(ctx)->orders;}};
    verify(!load->step(&convoy) && pair.requests==2 && pair.interrupted && !pair.touched && !pair.orders,
        "10103 second carrier pending terminates both cursors");
    pair={};pair.held=1;
    verify(!load->step(&convoy) && !pair.orders && !pair.requests,
        "10103 held seat is not redirected on next tick");
    pair={};
    verify(!load->step(&convoy) && pair.requests==2 && !pair.touched && !pair.orders,
        "10103 released seat after interruption uses a fresh cursor");
    PH_MapActionOps ops{};
    verify(!actions->action(&ops,513,0,0,nullptr,0) && !actions->action(&ops,512,-1,0,nullptr,0),
        "unowned action and invalid train index");
}
