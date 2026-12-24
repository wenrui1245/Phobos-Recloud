// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include <algorithm>
#include <climits>

namespace PhobosAI {
// X155. Input eligibility comes from the existing task-force identity
// index and current participant, not a scan of units or script entries.
struct Assault {
    int period{},budget=12;
    void bind(const PhobosRules::Rules& ai) {
        period=std::clamp(ai.number("AI.Strategy.AssaultPeriod",0,INT_MIN,INT_MAX),0,180000);
        if (period && period<600) period=600;
        budget=std::clamp(ai.number("AI.Strategy.ScanBudget",12,INT_MIN,INT_MAX),1,64);
    }
    int wave(int frame,int slot,int roster,int lastEpoch,bool active) const noexcept {
        if (!active || frame<0 || unsigned(slot)>=32 || roster<=0 ||
            period<600 || period>180000 || budget<1 || budget>64) return -1;
        const int epoch=frame/period;
        if (epoch==lastEpoch) return -1;
        uint32_t offset=uint32_t(epoch)*2654435761u+uint32_t(slot)*2246822519u;
        offset^=offset>>16;
        const int start=period/4+int(offset%unsigned(period/2));
        const int elapsed=frame%period-start;
        return elapsed>=0 && int64_t(elapsed)<=(std::max)(int64_t(90),int64_t(roster/budget)+2)
            ? epoch:-1;
    }
    struct Member {
        bool listed,armed,mobile,available,groupEligible;
        bool temporary,harvester,baseVehicle,deploysInto,engineer,loaded,aircraft;
        int capacity,ammo;
    };
    static bool eligible(const Member& m) noexcept {
        return m.listed && m.armed && m.mobile && m.available && m.groupEligible &&
            !m.temporary && !m.harvester && !m.baseVehicle && !m.deploysInto &&
            !m.engineer && !m.loaded && (!m.aircraft || m.capacity<=0 || m.ammo>0);
    }
};
}
