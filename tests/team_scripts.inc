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
    PH_MapActionOps ops{};
    verify(!actions->action(&ops,513,0,0,nullptr,0) && !actions->action(&ops,512,-1,0,nullptr,0),
        "unowned action and invalid train index");
}
