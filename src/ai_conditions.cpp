// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
#include "ai_conditions_api.h"
#include <cmath>
namespace {
int32_t __cdecl Validate(const PH_AIConditionGraphV1* g, uint32_t* depth, uint32_t cap) {
    if (!g || !g->nodes || !g->node_count || !depth || cap < g->node_count || (g->edge_count && !g->edges))
        return 0;
    uint32_t consumed = 0;
    // Configuration-time traversal is necessary to verify every DAG edge once.
    for (uint32_t i = 0; i < g->node_count; ++i) {
        const auto& n = g->nodes[i];
        if (n.kind < PH_AI_ALL || n.kind > PH_AI_CAPTURE_RAIDS || n.subject > PH_AI_NEUTRAL ||
            n.compare > PH_AI_NOT_EQUAL || !std::isfinite(n.value))
            return 0;
        uint32_t d = 1;
        if (n.kind <= PH_AI_NOT) {
            if (n.object || n.first != consumed || !n.count || (n.kind == PH_AI_NOT && n.count != 1) ||
                n.first > g->edge_count || n.count > g->edge_count - n.first)
                return 0;
            consumed += n.count;
            for (uint32_t j = 0; j < n.count; ++j) {
                const auto child = g->edges[n.first + j];
                if (child >= i || depth[child] >= 128) return 0;
                if (d < depth[child] + 1) d = depth[child] + 1;
            }
        } else {
            if (n.count || n.first) return 0;
            const bool keyed = n.kind == PH_AI_COUNT || n.kind == PH_AI_PREREQUISITE ||
                               n.kind == PH_AI_SUPER_WEAPON || n.kind == PH_AI_TECH_ROUTE;
            if (keyed ? n.object <= 0 : n.object != 0) return 0;
            if (n.kind == PH_AI_COUNT && (n.value < 0 || n.value > INT32_MAX || std::floor(n.value) != n.value))
                return 0;
            if (n.kind == PH_AI_SUPER_WEAPON && (n.value < 0 || n.value > 100)) return 0;
            if ((n.kind == PH_AI_PREREQUISITE || n.kind == PH_AI_LOW_POWER || n.kind == PH_AI_CAPTURE_RAIDS) &&
                n.value != 0 && n.value != 1)
                return 0;
        }
        depth[i] = d;
    }
    return consumed == g->edge_count;
}
bool Compare(double a, uint32_t op, double b) {
    switch (op) {
    case PH_AI_LESS:
        return a < b;
    case PH_AI_LESS_EQUAL:
        return a <= b;
    case PH_AI_EQUAL:
        return a == b;
    case PH_AI_GREATER_EQUAL:
        return a >= b;
    case PH_AI_GREATER:
        return a > b;
    case PH_AI_NOT_EQUAL:
        return a != b;
    default:
        return false;
    }
}
bool Visit(const PH_AIConditionGraphV1& g, uint32_t i, PH_AIConditionCacheV1* cache, uint64_t serial,
           void* context, PH_AIConditionReadV1 read) {
    auto& c = cache[i];
    if (c.serial == serial) return c.result != 0;
    const auto& n = g.nodes[i];
    bool result = false;
    if (n.kind == PH_AI_ALL || n.kind == PH_AI_ANY) {
        result = n.kind == PH_AI_ALL;
        for (uint32_t j = 0; j < n.count; ++j) {
            const bool child = Visit(g, g.edges[n.first + j], cache, serial, context, read);
            if (child != (n.kind == PH_AI_ALL)) {
                result = child;
                break;
            }
        }
    } else if (n.kind == PH_AI_NOT)
        result = !Visit(g, g.edges[n.first], cache, serial, context, read);
    else {
        double value = 0;
        if (read(context, n.kind, n.subject, n.object, &value) == 1 && std::isfinite(value)) {
            if (n.kind == PH_AI_TECH_ROUTE)
                result = value != 0;
            else if (n.kind == PH_AI_PREREQUISITE || n.kind == PH_AI_LOW_POWER || n.kind == PH_AI_CAPTURE_RAIDS)
                result = (value != 0) == (n.value != 0);
            else
                result = Compare(value, n.compare, n.value);
        }
    }
    c.result = result;
    c.serial = serial;
    return result;
}
int32_t __cdecl Evaluate(const PH_AIConditionGraphV1* g, uint32_t root, PH_AIConditionCacheV1* cache, uint32_t cap,
                         uint64_t serial, void* context, PH_AIConditionReadV1 read) {
    if (!g || !g->nodes || root >= g->node_count || !cache || cap < g->node_count || !serial || !read) return 0;
    return Visit(*g, root, cache, serial, context, read);
}
} // namespace
extern "C" const PhobosAIConditionsV1* PhobosAIConditionsAPI() {
    static constexpr PhobosTriggerRulesV1 api{{sizeof(PhobosTriggerRulesV1), 1, Validate, Evaluate}, PhobosRules::trigger_rules};
    return &api.base;
}
