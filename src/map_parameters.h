// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstring>

namespace PhobosMap {
inline bool ScriptTarget(int32_t action, int32_t building, const char* mode, int32_t* encoded) noexcept {
    if (!encoded || building < 0 || building > 0xffff ||
        (action != 46 && action != 47 && action != 56 && action != 58)) return false;
    int32_t offset = 0x20000;
    if (mode) {
        if (!_stricmp(mode,"low")) offset = 0;
        else if (!_stricmp(mode,"high") || !_stricmp(mode,"hight")) offset = 0x10000;
        else if (!_stricmp(mode,"far")) offset = 0x30000;
    }
    *encoded = offset + building;
    return true;
}

// Presence facts come from the scenario owner. Never retain a borrowed filename.
enum class Next { Native, End, Regular, Alternate };
constexpr Next CampaignNext(bool skip, bool regular, bool alternate, bool positiveLocal,
                            bool positiveGlobal, int32_t globalOne) noexcept {
    if (!skip) return Next::Native;
    if (alternate && (positiveLocal || positiveGlobal || globalOne > 0)) return Next::Alternate;
    return regular ? Next::Regular : Next::End;
}
}
