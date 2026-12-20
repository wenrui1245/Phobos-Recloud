// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
#include "placing_api.h"
#ifdef YRPP_S2_PLACEMENT
#include "placing_candidates.h"
#include "yrpp_read.hpp"
#endif

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

uint32_t __cdecl ScheduleImpl(uint32_t elapsed) {
    if (elapsed >= 240u) {
        return static_cast<uint32_t>(PH_PLACE_CHECK | PH_PLACE_LAST);
    }

    uint32_t result = 0u;
    if ((elapsed % 8u) == 0u) {
        result |= static_cast<uint32_t>(PH_PLACE_CHECK);
    }
    if ((elapsed % 40u) == 0u) {
        result |= static_cast<uint32_t>(PH_PLACE_MOVE);
    }
    return result;
}

int32_t __cdecl AssignImpl(uint32_t units, uint32_t cells, uint32_t edges,
    const uint32_t* offsets, const uint32_t* choices, uint32_t* results) {
    try {
        if (units == 0u) {
            if (edges != 0u) {
                return 0;
            }
            if (offsets != nullptr && offsets[0] != 0u) {
                return 0;
            }
            return 1;
        }

        if (units > cells || units > edges || offsets == nullptr || results == nullptr) {
            return 0;
        }
        if (edges != 0u && choices == nullptr) {
            return 0;
        }
        if (offsets[0] != 0u || offsets[units] != edges) {
            return 0;
        }

        for (uint32_t u = 0u; u < units; ++u) {
            const uint32_t begin = offsets[u];
            const uint32_t end = offsets[u + 1u];
            if (begin > end || end > edges) {
                return 0;
            }
            if (begin == end) {
                return 0;
            }
        }

        for (uint32_t i = 0u; i < edges; ++i) {
            if (choices[i] >= cells) {
                return 0;
            }
        }

        // The host supplies dense candidate indices. Only compress sparse
        // caller ranges, so ordinary placement needs no edge sort or copy.
        std::vector<uint32_t> used_cells, remapped;
        uint32_t distinct_cells = cells;
        if (cells > edges) {
            used_cells.assign(choices, choices + edges);
            std::sort(used_cells.begin(), used_cells.end());
            used_cells.erase(std::unique(used_cells.begin(), used_cells.end()), used_cells.end());
            distinct_cells = static_cast<uint32_t>(used_cells.size());
            if (distinct_cells < units) return 0;
            remapped.reserve(edges);
            for (uint32_t i = 0; i < edges; ++i) {
                const auto it = std::lower_bound(used_cells.begin(), used_cells.end(), choices[i]);
                remapped.push_back(static_cast<uint32_t>(it - used_cells.begin()));
            }
            choices = remapped.data();
        }

        constexpr uint32_t kNone = 0xFFFFFFFFu;
        std::vector<uint32_t> match_cell(static_cast<std::size_t>(distinct_cells), kNone);
        std::vector<uint64_t> visited_cell(static_cast<std::size_t>(distinct_cells), 0u);
        std::vector<uint32_t> unit_cell(static_cast<std::size_t>(units), kNone);

        struct Frame {
            uint32_t unit;
            uint32_t next;
            uint32_t chosen;
        };

        std::vector<Frame> stack;
        uint64_t visit_stamp = 0u;

        const auto apply_stack = [&]() {
            for (const Frame& frame : stack) {
                match_cell[frame.chosen] = frame.unit;
                unit_cell[frame.unit] = frame.chosen;
            }
        };

        // Push a unit, preferring its first currently empty candidate. If one
        // exists, the stack already forms a complete augmenting path and is
        // applied immediately. The returned value says whether it succeeded.
        const auto push_unit = [&](uint32_t unit) -> bool {
            Frame frame{unit, offsets[unit], kNone};
            const uint32_t end = offsets[unit + 1u];
            for (uint32_t pos = frame.next; pos < end; ++pos) {
                const uint32_t cell = choices[pos];
                if (match_cell[cell] == kNone) {
                    frame.chosen = cell;
                    stack.push_back(frame);
                    apply_stack();
                    return true;
                }
            }
            stack.push_back(frame);
            return false;
        };

        const auto augment = [&](uint32_t root) -> bool {
            ++visit_stamp;
            stack.clear();
            if (push_unit(root)) {
                return true;
            }

            while (!stack.empty()) {
                Frame& top = stack.back();
                const uint32_t end = offsets[top.unit + 1u];
                bool descended = false;

                while (top.next < end) {
                    const uint32_t cell = choices[top.next++];
                    if (visited_cell[cell] == visit_stamp) {
                        continue;
                    }
                    visited_cell[cell] = visit_stamp;

                    const uint32_t occupant = match_cell[cell];
                    if (occupant == kNone) {
                        top.chosen = cell;
                        apply_stack();
                        return true;
                    }

                    top.chosen = cell;
                    if (push_unit(occupant)) {
                        return true;
                    }
                    descended = true;
                    break;
                }

                if (!descended) {
                    stack.pop_back();
                }
            }
            return false;
        };

        for (uint32_t u = 0u; u < units; ++u) {
            if (!augment(u)) {
                return 0;
            }
        }

        for (uint32_t u = 0u; u < units; ++u) {
            if (unit_cell[u] >= distinct_cells) {
                return 0;
            }
        }
        for (uint32_t u = 0u; u < units; ++u) {
            results[u] = used_cells.empty() ? unit_cell[u] : used_cells[unit_cell[u]];
        }
        return 1;
    } catch (...) {
        return 0;
    }
}

uint32_t __cdecl DecideImpl(uint32_t kind, uint32_t state, uint32_t elapsed,
                            uint32_t since_move, uint32_t* delay) {
    if (!delay) return PH_AUTO_ABORT;
    *delay=0;
    if (kind!=PH_AUTO_DEPLOY && kind!=PH_AUTO_AI) return PH_AUTO_ABORT;
    // A clear site on the deadline can still complete. Use relative intervals
    // so a delayed native mission tick never skips the next evacuation.
    if (state==PH_AUTO_CLEAR) return PH_AUTO_PLACE;
    if (state!=PH_AUTO_MOBILE || elapsed>=240u) return PH_AUTO_ABORT;
    *delay=8u-elapsed%8u;
    if (since_move>=40u) return PH_AUTO_MOVE;
    *delay=std::min(*delay,40u-since_move);
    return PH_AUTO_WAIT;
}

#ifdef YRPP_S2_PLACEMENT
// Adapted from Phobos-Mix BuildingTypeExt::CleanUpBuildingSpace, step 1.
// Native placement has already checked ownership and mobility. Preserve
// x64's destination + active motion rule instead of guessing current speed.
int32_t __cdecl SelectImpl(uint32_t count, const PH_SiteOccupantV1* rows, uint32_t* mask) {
    if (!rows || !mask || count == 0 || count > PH_SITE_BATCH) return 0;
    uint32_t selected = 0;
    // Each borrowed foundation occurrence must be inspected; bounded to 32,
    // allocation-free, only on the host placement attempt (never a world scan).
    for (uint32_t i = 0; i < count; ++i) {
        const auto& row = rows[i];
        if (row.kind < YR_TECHNO_INFANTRY || row.kind > YR_TECHNO_BUILDING || row.excluded > 1u ||
            (row.motion & ~uint32_t(YR_FOOT_HAS_DESTINATION | YR_FOOT_MOVING))) return 0;
        const YRpp::MotionView motion{row.motion};
        if ((row.kind == YR_TECHNO_INFANTRY || row.kind == YR_TECHNO_UNIT) && !row.excluded &&
            (!motion.HasDestination() || !motion.IsMovingNow())) selected |= uint32_t{1} << i;
    }
    *mask = selected;
    return 1;
}
constexpr auto tableSize = sizeof(PhobosSiteSelectionV1);
#else
constexpr auto tableSize = sizeof(PhobosSiteRulesV1);
#endif
constexpr PhobosSiteRulesV1 siteRules = {
    {{tableSize, &ScheduleImpl, &AssignImpl}, &DecideImpl}, PhobosRules::placement_rules
};

} // namespace

extern "C" const PhobosPlacingV1* __cdecl PhobosPlacingAPI() {
#ifdef YRPP_S2_PLACEMENT
    static constexpr PhobosSiteSelectionV1 table{siteRules, &SelectImpl};
    return &table.base.base.base;
#else
    return &siteRules.base.base;
#endif
}
