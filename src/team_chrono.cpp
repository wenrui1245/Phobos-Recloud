// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_chrono_api.h"
#include "yrpp_coord.hpp"

namespace {
int32_t __cdecl Plan(const PH_ChronoRequestV1* r, int32_t* x, int32_t* y)
{
    if (!r || !x || !y) return PH_CHRONO_SKIP;
    if (!r->ready) {
        // Compare completed charge as in the documented script and native
        // actions 56/57. Integer division of remaining time loses the fraction.
        if (r->duration <= 0 || r->remaining < 0 || r->remaining > r->duration) return PH_CHRONO_SKIP;
        const float charge = float(r->duration-r->remaining) / r->duration;
        return charge >= r->minimum_charge ? PH_CHRONO_WAIT : PH_CHRONO_SKIP;
    }
    const double dx = double(r->home_x) - r->enemy_x;
    const double dy = double(r->home_y) - r->enemy_y;
    // Both endpoints are horizontal lepton coordinates. Widen before subtracting.
    const YRpp::CoordStruct home{r->home_x, r->home_y, 0};
    const double length = home.DistanceFrom({r->enemy_x, r->enemy_y, 0});
    const double cells = double(r->safe_distance) + r->extra_distance;
    if (length == 0.0 && cells != 0.0) return PH_CHRONO_SKIP;
    const double scale = length == 0.0 ? 0.0 : cells / length;
    constexpr double units = YRpp::Unsorted::LeptonsPerCell;
    const double tx = r->enemy_x / units + dx * scale;
    const double ty = r->enemy_y / units + dy * scale;
    if (tx < 0 || ty < 0 || tx > INT16_MAX || ty > INT16_MAX) return PH_CHRONO_SKIP;
    *x = int32_t(tx);
    *y = int32_t(ty);
    return PH_CHRONO_LAUNCH;
}
}

extern "C" const PhobosTeamChronoV1* PhobosTeamChronoAPI()
{
    static constexpr PhobosTeamChronoV1 api{sizeof(PhobosTeamChronoV1),1,Plan};
    return &api;
}
