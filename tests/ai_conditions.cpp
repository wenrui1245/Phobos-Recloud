// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_conditions_api.h"
#include <cstdlib>
extern "C" const PhobosAIConditionsV1* PhobosAIConditionsAPI();
static int calls;
static int32_t __cdecl Read(void*, uint32_t, uint32_t, int32_t, double* out) {
    ++calls;
    *out = 10;
    return 1;
}
static void Check(bool x) {
    if (!x) std::abort();
}
int main() {
    const auto* api = PhobosAIConditionsAPI();
    PH_AIConditionNodeV1 n[] = {{5, 0, 0, 0, PH_AI_MONEY, PH_AI_SELF, PH_AI_GREATER},
                                {0, 0, 0, 2, PH_AI_ALL, 0, 0},
                                {0, 0, 2, 1, PH_AI_NOT, 0, 0}};
    uint32_t edges[] = {0, 0, 1}, depth[3]{};
    PH_AIConditionGraphV1 g{n, edges, 3, 3};
    PH_AIConditionCacheV1 cache[3]{};
    Check(api->validate(&g, depth, 3) == 1 && depth[2] == 3);
    Check(api->evaluate(&g, 1, cache, 3, 1, nullptr, Read) == 1 && calls == 1);
    Check(api->evaluate(&g, 2, cache, 3, 1, nullptr, Read) == 0 && calls == 1);
    n[0].value = 20;
    calls = 0;
    Check(api->evaluate(&g, 1, cache, 3, 2, nullptr, Read) == 0 && calls == 1);
    n[2].first = 0;
    Check(!api->validate(&g, depth, 3));
    n[2].first = 2;
    edges[0] = 1;
    Check(!api->validate(&g, depth, 3));
    edges[0] = 0;
    n[0].kind = PH_AI_COUNT;
    Check(!api->validate(&g, depth, 3));
    n[0].object = 1;
    Check(api->validate(&g, depth, 3));
    Check(!api->evaluate(&g, 0, cache, 3, 0, nullptr, Read));
    PH_AIConditionNodeV1 chain[129]{};
    uint32_t links[128]{}, scratch[129]{};
    chain[0] = {0, 0, 0, 0, PH_AI_MONEY, 0, 0};
    for (uint32_t i = 1; i < 129; ++i) {
        links[i - 1] = i - 1;
        chain[i] = {0, 0, i - 1, 1, PH_AI_NOT, 0, 0};
    }
    PH_AIConditionGraphV1 deep{chain, links, 128, 127};
    Check(api->validate(&deep, scratch, 129));
    deep.node_count = 129;
    deep.edge_count = 128;
    Check(!api->validate(&deep, scratch, 129));
}
