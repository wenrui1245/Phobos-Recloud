// SPDX-License-Identifier: GPL-3.0-or-later
#include "strike_api.h"
#include <cstdint>

namespace StrikeCheck {
constexpr int kCap = 8;
struct Mock {
    PH_StrikeOps ops{};
    int32_t traits[kCap]{}, vals[kCap]{}, lows[kCap]{}, highs[kCap]{};
    int32_t slot = 1, wp_x = 100, wp_y = 200, n = 0, i = 0, calls = 0;
    int32_t mode = 0, wp_calls = 0;
    void Clear() { n = i = calls = mode = 0; }
    void Push(int32_t v) { vals[n++] = v; }
    void Geo(int32_t a, int32_t b, int32_t c, int32_t d) {
        ops.sum_min = a; ops.sum_max = b; ops.diff_min = c; ops.diff_max = d;
    }
};
int32_t __cdecl Resolve(void* c, int32_t h) {
    auto* m = static_cast<Mock*>(c);
    return h == 7 ? m->slot : -1;
}
int32_t __cdecl Traits(void* c, int32_t s) {
    auto* m = static_cast<Mock*>(c);
    return s >= 0 && s < kCap ? m->traits[s] : 0;
}
int32_t __cdecl Waypoint(void* c, int32_t idx, int32_t* x, int32_t* y) {
    auto* m = static_cast<Mock*>(c);
    ++m->wp_calls;
    if (idx != 5 || m->wp_x < 0) return 0;
    *x = m->wp_x; *y = m->wp_y;
    return 1;
}
int32_t __cdecl Random(void* c, int32_t lo, int32_t hi, int32_t* out) {
    auto* m = static_cast<Mock*>(c);
    if (m->calls < kCap) { m->lows[m->calls] = lo; m->highs[m->calls] = hi; }
    ++m->calls;
    if (m->mode == 1) return 0;
    int32_t v = m->mode == 2 ? hi + 1 : m->i < m->n ? m->vals[m->i++] : lo;
    *out = v;
    return 1;
}
void Init(Mock& m) {
    m = Mock{};
    m.ops = {&m, 4, 2, -1, 0, -32767, 32767, Resolve, Traits, Waypoint, Random};
    for (int s = 0; s < 4; ++s) m.traits[s] = PH_STRIKE_VALID;
    m.traits[0] |= PH_STRIKE_HUMAN;
}
} // namespace StrikeCheck

static void CheckStrike(const PhobosMapStrikeV1* api,
                        void (*verify)(bool, const char*))
{
    if (!verify) return;
    using namespace StrikeCheck;
    verify(api && api->struct_size == sizeof(PhobosMapStrikeV1) &&
               api->semantics == 1 && api->plan, "strike API header");
    if (!api || !api->plan) return;
    Mock m; PH_StrikePlan out{}; Init(m);
    const PH_StrikeOps* o = &m.ops;
    auto fail = [&](const PH_StrikeOps* p, int32_t id, int32_t w, int32_t h,
                    int32_t x, int32_t y, const char* msg) {
        PH_StrikePlan s{9, 8, 7};
        bool ok = api->plan(p, id, w, h, x, y, &s) == 0 &&
                  s.slot == 9 && s.x == 8 && s.y == 7;
        verify(ok, msg);
    };
    verify(api->plan(o, 505, 0, 7, 0, 0, &out) == 1 &&
               out.slot == 1 && out.x == 0 && out.y == 0, "fixed odd/even sum");
    m.Geo(30, 31, -10, 10);
    verify(api->plan(o, 505, 0, 7, 10, 20, &out) == 1 &&
               out.x == 10 && out.y == 20, "fixed even/odd sum");
    const int32_t bad_geo[][4] = {{0, 2, -1, 0}, {-1, 1, -1, 0},
        {3, 2, -1, 0}, {-65536, 0, -1, 0}, {-1, 65536, -1, 0},
        {-1, 0, -65536, 0}, {-1, 0, 0, 65536}, {-1, 0, 1, -1}};
    for (const auto& g : bad_geo) {
        m.Geo(g[0], g[1], g[2], g[3]); m.Clear();
        PH_StrikePlan s{9, 8, 7};
        verify(api->plan(o, 505, 0, 7, -1, -1, &s) == 0 && s.slot == 9 &&
               s.x == 8 && s.y == 7 && m.calls == 0, "bad geometry");
    }
    Init(m);
    fail(o, 504, 0, 7, 0, 0, "bad action id");
    fail(o, 505, 2, 7, 0, 0, "bad weapon");
    fail(o, 505, 0, -4, 0, 0, "bad selector");
    fail(o, 505, 0, 8, 0, 0, "unknown house");
    fail(o, 505, 0, 7, 32768, 0, "target outside map");
    m.slot = 4; fail(o, 505, 0, 7, 0, 0, "resolved slot"); m.slot = 1;
    verify(api->plan(nullptr, 505, 0, 7, 0, 0, &out) == 0, "null ops");
    verify(api->plan(o, 505, 0, 7, 0, 0, nullptr) == 0, "null result");
    PH_StrikeOps b = m.ops;
    b.traits = nullptr; fail(&b, 505, 0, 7, 0, 0, "missing traits");
    b = m.ops; b.resolve = nullptr; fail(&b, 505, 0, 7, 0, 0, "missing resolve");
    b = m.ops; b.waypoint = nullptr; fail(&b, 506, 0, 7, 5, 0, "missing waypoint");
    m.Geo(1, 4, -2, 2); b = m.ops; b.random = nullptr;
    fail(&b, 505, 0, 7, -1, -1, "missing random");
    Init(m); m.Geo(29, 30, -10, -10);
    m.traits[1] = PH_STRIKE_VALID | PH_STRIKE_HUMAN;
    m.traits[2] = PH_STRIKE_VALID | PH_STRIKE_NEUTRAL;
    verify(api->plan(o, 505, 0, -2, 10, 20, &out) == 1 &&
               out.slot == 2 && m.calls == 0, "-2 first neutral");
    m.Clear(); m.Push(1);
    verify(api->plan(o, 505, 0, -3, 10, 20, &out) == 1 && out.slot == 1 &&
               m.calls == 1 && m.lows[0] == 0 && m.highs[0] == 1, "-3 human RNG");
    m.traits[3] = PH_STRIKE_VALID | PH_STRIKE_DEFEATED; m.Clear(); m.Push(0);
    verify(api->plan(o, 505, 0, -1, 10, 20, &out) == 1 && out.slot == 0 &&
               m.calls == 1 && m.lows[0] == 0 && m.highs[0] == 1, "-1 nonneutral RNG");
    Init(m); m.Geo(299, 300, -100, -100);
    verify(api->plan(o, 506, 0, 7, 5, -999, &out) == 1 && out.x == 100 &&
               out.y == 200 && m.wp_calls == 1 && m.calls == 0, "506 waypoint");
    m.wp_x = 32768; fail(o, 506, 0, 7, 5, 0, "waypoint out of map");
    Init(m); m.Geo(-10, 32769, -65535, 65535); m.Push(5);
    verify(api->plan(o, 505, 0, 7, -1, 0, &out) == 1 && out.x == 5 &&
               out.y == 0 && m.calls == 1 && m.lows[0] == 0 &&
               m.highs[0] == 32767, "random x clamped");
    m.Clear(); m.Geo(19, 30, -5, 5); m.Push(15);
    verify(api->plan(o, 505, 0, 7, 10, -1, &out) == 1 && out.x == 10 &&
               out.y == 15 && m.calls == 1 && m.lows[0] == 9 &&
               m.highs[0] == 15, "random y intersected");
    m.Clear(); m.Geo(19, 20, -1, -1);
    verify(api->plan(o, 505, 0, 7, -1, 10, &out) == 1 && out.x == 9 &&
               out.y == 10 && m.calls == 0, "singleton axis no RNG");
    m.Clear(); m.Geo(19, 30, -5, 5); m.mode = 1;
    fail(o, 505, 0, 7, -1, 10, "random failure");
    m.mode = 2; fail(o, 505, 0, 7, -1, 10, "random out of range");
    Init(m); m.Geo(1, 6, -2, 2); m.ops.house_count = 2;
    m.Push(-2); m.Push(2); m.Push(1);
    verify(api->plan(o, 505, 0, -1, -1, -1, &out) == 1 && out.slot == 1 &&
               out.x == 2 && out.y == 4 && m.calls == 3 && m.lows[0] == -2 &&
               m.highs[0] == 2 && m.lows[1] == 0 && m.highs[1] == 2 &&
               m.lows[2] == 0 && m.highs[2] == 1, "both random RNG order");
    Init(m);
    m.Geo(19, 20, -1, -1);
    m.traits[0] |= PH_STRIKE_OBSERVER;
    fail(o, 505, 0, -3, -1, -1, "observer is not an eligible human");
    verify(!m.calls, "empty pool consumes no RNG");
    m.Clear(); m.Geo(2, 3, -1, -1);
    verify(api->plan(o, 505, 0, 7, -1, -1, &out) == 1 && out.x == 1 &&
               out.y == 2 && m.calls == 0, "negative odd diff even/odd sum");
}
