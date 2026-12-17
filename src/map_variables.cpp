// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Mix Ext/TAction, Ext/TEvent and Ext/Script share the same two
// variable scopes. All state and notifications belong to the calling host.
#include "map_variables.h"
#include <utility>

namespace {
// Scope groups in each ID range: local/global destination, first with an
// immediate operand, then with a local source, then with a global source.
enum Source { Immediate, Local, Global };

bool Read(const PH_VariableOps* ops, bool global, int32_t index, int32_t& value)
{
    return ops && ops->get && ops->get(ops->context, global, index, &value) == 1;
}

bool Operand(const PH_VariableOps* ops, Source source, int32_t& operand)
{
    return source == Immediate || Read(ops, source == Global, operand, operand);
}

void Edit(const PH_VariableOps* ops, bool global, int32_t index, int32_t operation,
    Source source, int32_t rhs)
{
    int32_t lhs;
    if (!ops || !ops->put || !Read(ops,global,index,lhs) || !Operand(ops,source,rhs)) return;
    // Keep the original low 32 bits without relying on signed overflow.
    const auto a = uint32_t(lhs), b = uint32_t(rhs);
    int32_t result;
    switch (operation) {
    case 0: result = rhs; break;
    case 1: result = int32_t(a + b); break;
    case 2: result = int32_t(a - b); break;
    case 3: result = int32_t(a * b); break;
    case 4: case 5:
        if (!rhs || (lhs == INT32_MIN && rhs == -1)) return;
        result = operation == 4 ? lhs / rhs : lhs % rhs;
        break;
    case 6: case 7:
        if (b >= 32) return;
        result = operation == 6 ? int32_t(a << b) : lhs >> b;
        break;
    case 8: result = ~lhs; break;
    case 9: result = lhs ^ rhs; break;
    case 10: result = lhs | rhs; break;
    case 11: result = lhs & rhs; break;
    default: return;
    }
    ops->put(ops->context,global,index,result);
}

int32_t __cdecl Action(const PH_VariableOps* ops, int32_t id, int32_t index,
    int32_t p3, int32_t p4, int32_t p5, int32_t p6)
{
    int32_t value;
    switch (id) {
    case 501:
    case 504:
        Edit(ops,p5 != 0,index,p3,id == 501 ? Immediate : (p6 ? Global : Local),p4);
        break;
    case 502:
        if (p3 > p4) std::swap(p3,p4);
        // A missing destination must not advance the scenario random stream.
        if (ops && ops->put && ops->random_range && int64_t(p4) - p3 < INT32_MAX &&
            Read(ops,p5 != 0,index,value) && ops->random_range(ops->context,p3,p4,&value) == 1)
            ops->put(ops->context,p5 != 0,index,value);
        break;
    case 503:
        if (ops && ops->print && Read(ops,p3 != 0,index,value)) ops->print(ops->context,value);
        break;
    default: return 0;
    }
    return 1;
}

int32_t __cdecl Script(const PH_VariableOps* ops, int32_t id, int32_t arg)
{
    if (id < 18000 || id > 18071) return 0;
    const int offset = id - 18000;
    const auto bits = uint32_t(arg); // Mix uses LOWORD and HIWORD, both unsigned.
    Edit(ops, (offset / 12) % 2, bits & 0xffffu, offset % 12, Source(offset / 24), bits >> 16);
    return 1;
}

// TEvent.String is a 24-byte INI token. Parse only that token, once per
// check, without allocating or letting malformed input select variable 0.
bool Decimal(const char* text, int32_t& result)
{
    if (!text) return false;
    const bool negative = *text == '-';
    const unsigned start = negative || *text == '+';
    uint32_t value = 0;
    for (unsigned i = start; i < 24; ++i) {
        if (!text[i]) {
            if (i == start) return false;
            result = int32_t(negative ? 0u - value : value);
            return true;
        }
        const unsigned digit = unsigned(text[i] - '0');
        if (digit > 9 || value > (uint32_t(INT32_MAX) + negative - digit) / 10) return false;
        value = value * 10 + digit;
    }
    return false;
}

int32_t __cdecl Event(const PH_VariableOps* ops, int32_t id, int32_t index, const char* text)
{
    if (id < 500 || id > 535) return 0;
    const int offset = id - 500;
    int32_t lhs, rhs;
    if (!Read(ops,(offset / 6) % 2,index,lhs) || !Decimal(text,rhs) ||
        !Operand(ops,Source(offset / 12),rhs)) return 0;
    switch (offset % 6) {
    case 0: return lhs > rhs;
    case 1: return lhs < rhs;
    case 2: return lhs == rhs;
    case 3: return lhs >= rhs;
    case 4: return lhs <= rhs;
    default: return (lhs & rhs) != 0;
    }
}
}

extern "C" const PhobosMapVariablesV1* PhobosMapVariablesAPI()
{
    static constexpr PhobosMapVariablesV1 service{sizeof(service),1,Action,Event,Script};
    return &service;
}
