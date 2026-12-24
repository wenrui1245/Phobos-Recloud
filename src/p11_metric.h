// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selected_display_api.h"
#include <cstring>

namespace PhobosDisplay {
inline int ValueKind(const char* key, int fallback)
{
    if (!*key) return fallback;
    if (!_stricmp(key,"Health")) return PH_VALUE_HP;
    if (!_stricmp(key,"Ammo")) return PH_VALUE_AMMO;
    if (!_stricmp(key,"Passengers")) return PH_VALUE_PASSENGERS;
    if (!_stricmp(key,"Tiberium") || !_stricmp(key,"Storage")) return PH_VALUE_STORAGE;
    if (!_stricmp(key,"MindControl")) return PH_VALUE_MIND_CONTROL;
    if (!_stricmp(key,"Spawns")) return PH_VALUE_SPAWNS;
    if (!_stricmp(key,"Experience")) return PH_VALUE_EXPERIENCE;
    if (!_stricmp(key,"Occupants")) return PH_VALUE_OCCUPANTS;
    if (!_stricmp(key,"GattlingStage")) return PH_VALUE_GATTLING_STAGE;
    if (!_stricmp(key,"ROF")) return PH_VALUE_ROF;
    if (!_stricmp(key,"Reload")) return PH_VALUE_RELOAD;
    if (!_stricmp(key,"SpawnTimer")) return PH_VALUE_SPAWN_TIMER;
    if (!_stricmp(key,"GattlingTimer")) return PH_VALUE_GATTLING_TIMER;
    if (!_stricmp(key,"ProduceCash")) return PH_VALUE_CASH;
    if (!_stricmp(key,"SuperWeapon")) return PH_VALUE_SUPER;
    if (!_stricmp(key,"IronCurtain")) return PH_VALUE_IRON;
    if (!_stricmp(key,"TemporalLife")) return PH_VALUE_TEMPORAL;
    if (!_stricmp(key,"FactoryProcess")) return PH_VALUE_FACTORY;
    return PH_VALUE_NONE;
}
}
