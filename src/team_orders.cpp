// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_orders_api.h"
#include "yrpp_events.hpp"

namespace {
bool EmptyPlane(const PH_OrderMemberV1& m)
{
    return m.airport_bound && YRpp::AmmoView{m.ammo,m.capacity}.Empty();
}

int32_t __cdecl Step(const PH_OrderOpsV1* ops, int32_t id, int32_t arg,
    int32_t first, int32_t remaining, int32_t* delay)
{
    if (!ops || !ops->next || !ops->issue || !delay) return 0;
    *delay = -1;
    YRpp::MemberOrders<PH_OrderOpsV1,PH_OrderMemberV1> orders(*ops);
    PH_OrderMemberV1 m{};
    if (id == 10101) {
        bool ready = true;
        for (bool start = true; orders.Next(start,m); start = false) {
            if (!YRpp::AmmoView{m.ammo,m.capacity}.NeedsReload()) continue;
            if (m.airport_bound) orders.Issue(PH_ORDER_RETURN);
            else if (m.aircraft || !m.self_reload) continue;
            ready = false;
        }
        return ready;
    }
    if (id != 10100 && id != 10102) return 0;
    if (arg < 0) return 1;
    if (first) *delay = remaining = arg > INT32_MAX / 15 ? INT32_MAX : arg * 15;
    if (id == 10100) {
        if (first) {
            for (bool start = true; orders.Next(start,m); start = false) orders.Issue(PH_ORDER_AREA);
        }
        return remaining <= 0;
    }
    if (arg && remaining <= 0) return 1;

    int best = -1;
    for (bool start = true; orders.Next(start,m); start = false) {
        if (EmptyPlane(m)) {
            orders.Issue(PH_ORDER_RETURN);
        } else if ((m.initiated || m.aircraft) && m.leadership > best) {
            best = m.leadership;
            orders.Issue(PH_ORDER_SELECT);
        }
    }
    if (best < 0) return 1;

    bool together = true;
    for (bool start = true; orders.Next(start,m); start = false) {
        if (m.leader) orders.Issue(PH_ORDER_HOLD);
        else if (EmptyPlane(m)) continue;
        else if (!m.nearby) {
            together = false;
            orders.Issue(PH_ORDER_FOLLOW);
        } else if (!m.attacking) orders.Issue(PH_ORDER_AREA);
    }
    return !arg && together;
}
}

extern "C" const PhobosTeamOrdersV1* PhobosTeamOrdersAPI()
{
    static constexpr PhobosTeamOrdersV1 api{sizeof(PhobosTeamOrdersV1),1,Step};
    return &api;
}
