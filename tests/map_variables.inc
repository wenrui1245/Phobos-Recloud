// SPDX-License-Identifier: GPL-3.0-or-later
#include "map_variables.h"
#include <initializer_list>

static void CheckMapVariables(const PhobosMapVariablesV1* api, void (*verify)(bool,const char*))
{
    verify(api && api->struct_size == sizeof(*api) && api->semantics == 1 &&
        api->action && api->event && api->script, "map variable ABI");
    // The sparse ledger belongs to the host. Index capacity and the two
    // scopes are independent of the packed 16-bit operands of team scripts.
    {
        struct Values {int32_t value[2]{-7,11};int draws{},writes{};} slots;
        const PH_VariableOps sparse{&slots,
            [](void* p,int scope,int index,int* out)->int {
                if (unsigned(scope)>1 || index!=INT32_MAX) return 0;
                *out=static_cast<Values*>(p)->value[scope];
                return 1;
            },
            [](void* p,int scope,int index,int value) {
                auto& s=*static_cast<Values*>(p);
                ++s.writes;
                if (unsigned(scope)<=1 && index==INT32_MAX) s.value[scope]=value;
            },
            [](void* p,int,int,int*)->int {++static_cast<Values*>(p)->draws;return 0;},nullptr};
        verify(api->event(&sparse,502,INT32_MAX,"-7") &&
               api->event(&sparse,508,INT32_MAX,"11"),"same sparse local and global index");
        verify(api->action(&sparse,504,INT32_MAX,1,INT32_MAX,0,1) &&
               slots.value[0]==4 && slots.value[1]==11,"global source to sparse local target");
        verify(api->action(&sparse,501,INT32_MAX,0,INT32_MIN,1,0) &&
               api->event(&sparse,508,INT32_MAX,"-2147483648") && slots.value[0]==4,
               "minimum signed value at maximum global key");
        verify(api->action(&sparse,502,INT32_MAX-1,0,100,1,0) && !slots.draws && slots.writes==2,
               "undeclared sparse destination neither draws nor allocates");
    }
    struct Probe {
        int lhs = 13, rhs = 3;
        int dest = -1, source = -1, index = -1, result{}, printed{};
        int reads{}, writes{}, draws{}, prints{};
        bool rejectDraw{};
    } probe;
    const PH_VariableOps ops{&probe,
        [](void* ctx, int scope, int index, int* value) -> int {
            auto& p = *static_cast<Probe*>(ctx);
            ++p.reads;
            if (index == 17) { p.dest = scope; *value = p.lhs; }
            else if (index == 3) { p.source = scope; *value = p.rhs; }
            else return 0;
            return 1;
        },
        [](void* ctx, int scope, int index, int value) {
            auto& p = *static_cast<Probe*>(ctx);
            ++p.writes;
            p.dest = scope;
            p.index = index;
            p.result = value;
        },
        [](void* ctx, int low, int high, int* value) -> int {
            auto& p = *static_cast<Probe*>(ctx);
            ++p.draws;
            if (p.rejectDraw || low != -4 || high != 9) return 0;
            *value = -2;
            return 1;
        },
        [](void* ctx, int value) {
            auto& p = *static_cast<Probe*>(ctx);
            ++p.prints;
            p.printed = value;
        }};

    // Verify every Mix ID, destination, source and operator on the exported table.
    constexpr int results[]{3,16,10,39,4,1,104,1,-14,14,15,1};
    struct Group { int event, script, dest, source; };
    constexpr Group groups[]{
        {500,18000,0,-1},{506,18012,1,-1},{512,18024,0,0},
        {518,18036,1,0},{524,18048,0,1},{530,18060,1,1}};
    for (const auto& g : groups) {
        const int reads = g.source < 0 ? 1 : 2;
        for (int op = 0; op < 12; ++op) {
            auto changed = [&] {
                return probe.reads == reads && probe.writes == 1 && probe.index == 17 &&
                    probe.dest == g.dest && probe.source == g.source && probe.result == results[op];
            };
            probe = {};
            verify(api->script(&ops,g.script+op,(3<<16)|17) == 1 && changed(),"script variable operation");
            probe = {};
            verify(api->action(&ops,g.source < 0 ? 501 : 504,17,op,3,g.dest,g.source) == 1 &&
                changed(),"trigger variable operation");
        }
        for (const int lhs : {-4,3,13}) {
            const bool outcomes[]{lhs>3,lhs<3,lhs==3,lhs>=3,lhs<=3,(lhs&3)!=0};
            for (int op = 0; op < 6; ++op) {
                probe = {};
                probe.lhs = lhs;
                verify(api->event(&ops,g.event+op,17,"3") == int(outcomes[op]) &&
                    probe.reads == reads && probe.dest == g.dest && probe.source == g.source &&
                    !probe.writes,"event variable comparison");
            }
        }
    }

    probe = {};
    verify(api->action(&ops,502,17,9,-4,2,0) && probe.dest == 1 && probe.result == -2 &&
        probe.draws == 1 && probe.writes == 1,"random inclusive bounds and global scope");
    probe.rejectDraw = true;
    verify(api->action(&ops,502,17,-4,9,0,0) && probe.draws == 2 && probe.writes == 1,
        "rejected random draw does not write");
    verify(api->action(&ops,502,17,INT32_MIN,0,0,0) && api->action(&ops,502,2,-4,9,0,0) &&
        probe.draws == 2 && probe.writes == 1,"invalid range and missing destination consume no randomness");
    probe.lhs = -9999;
    verify(api->action(&ops,503,17,1,0,0,0) && api->action(&ops,503,5,0,0,0,0) &&
        probe.prints == 1 && probe.printed == -9999 && probe.dest == 1 && probe.writes == 1,
        "print uses parameter 3 and never mutates");
    probe = {};
    probe.lhs = INT32_MIN;
    verify(api->event(&ops,502,17,"-2147483648") && api->event(&ops,501,17,"+2147483647") &&
        !api->event(&ops,501,17,"2147483648") && !api->event(&ops,501,17,"3x") &&
        !api->event(&ops,501,17,"") && !api->event(&ops,501,17,nullptr) &&
        !api->event(&ops,513,17,"4") && !api->event(&ops,501,4,"3"),"event boundary and missing operands");
    verify(api->action(&ops,501,17,4,0,0,0) && api->action(&ops,501,17,5,-1,0,0) &&
        api->action(&ops,501,17,6,-1,0,0) && api->action(&ops,501,17,7,32,0,0) &&
        api->action(&ops,501,17,12,3,0,0) && api->script(&ops,18024,(4<<16)|17) &&
        api->script(&ops,18000,4) && !probe.writes,"undefined math or missing slots advance without mutation");
    verify(api->action(&ops,501,17,7,31,0,0) && probe.result == -1,"signed shift");
    probe.lhs = INT32_MAX;
    verify(api->action(&ops,501,17,1,1,0,0) && probe.result == INT32_MIN,"32-bit wrap");
    verify(api->script(&ops,18000,int32_t(0xffff0011u)) && probe.result == 65535,"unsigned HIWORD");
    verify(!api->action(&ops,500,17,1,1,0,0) && !api->action(&ops,505,17,1,1,0,0) &&
        !api->script(&ops,17999,17) && !api->script(&ops,18072,17) &&
        !api->event(&ops,499,17,"1") && !api->event(&ops,536,17,"1"),"other domains left untouched");
    verify(!api->event(nullptr,500,17,"3") && api->script(nullptr,18000,17) &&
        api->action(nullptr,502,17,1,9,0,0),"missing callbacks are safe");
}
