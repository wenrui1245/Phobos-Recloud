// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "anim_visual.h"
// Mix Ext/Anim/Hooks.cpp:52-130. ApplyOncePerLoop is independent;
// ApplyFirepowerMult belongs to the invoker branch. The host alone owns
// the instance's clock, original house, multiplier, and actual damage.
namespace PhobosSimulation::AnimDamage {
using namespace PhobosRules;
static_assert(YR_B_ANIM_ONCE==1 && YR_B_ANIM_POWER==2 && YR_B_ANIM_BY_INVOKER==4);
struct Defaults {
    bool credit{},power{};
    explicit Defaults(const Rules& combat,bool full=true,bool active=true)
        :credit(active && combat.flag("AnimDamage.DealtByInvoker",0)!=0),
         power(full && combat.flag("AnimDamage.ApplyFirepowerMult",0)!=0) {}
    uint8_t read(const Rules& type,bool full=true) const {
        const PhobosVisual::Art art{type};
        uint8_t mask=full && art.flag("Damage.ApplyOncePerLoop") ? YR_B_ANIM_ONCE : 0;
        if (art.flag("Damage.DealtByInvoker",credit)) {
            mask|=YR_B_ANIM_BY_INVOKER;
            if (full && art.flag("Damage.ApplyFirepowerMult",power)) mask|=YR_B_ANIM_POWER;
        }
        return mask;
    }
};
}
