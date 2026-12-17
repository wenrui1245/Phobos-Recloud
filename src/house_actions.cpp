// SPDX-License-Identifier: GPL-3.0-or-later
#include "house_actions_api.h"

namespace {
bool ValidShift(int32_t shift)
{
    return shift >= 0 && shift < 32;
}

bool ValidOperation(int32_t operation, int32_t operand)
{
    if (operation < 0 || operation > 11) return false;
    if (operation == 4 || operation == 5) return operand != 0;
    if (operation == 6 || operation == 7) return ValidShift(operand);
    return true;
}

bool ApplyOperation(int32_t current, int32_t operation, int32_t operand,
                    int32_t& result)
{
    if (!ValidOperation(operation, operand)) return false;
    const uint32_t cur = static_cast<uint32_t>(current);
    const uint32_t op = static_cast<uint32_t>(operand);
    int32_t value = 0;
    switch (operation) {
    case 0: value = operand; break;
    case 1: value = static_cast<int32_t>(cur + op); break;
    case 2: value = static_cast<int32_t>(cur - op); break;
    case 3: value = static_cast<int32_t>(cur * op); break;
    case 4:
        value = (current == INT32_MIN && operand == -1) ? INT32_MIN
                                                        : current / operand;
        break;
    case 5:
        value = (current == INT32_MIN && operand == -1) ? 0 : current % operand;
        break;
    case 6: value = static_cast<int32_t>(cur << op); break;
    case 7: value = current >> op; break; // C++20 arithmetic shift.
    case 8: value = static_cast<int32_t>(~cur); break;
    case 9: value = static_cast<int32_t>(cur ^ op); break;
    case 10: value = static_cast<int32_t>(cur | op); break;
    default: value = static_cast<int32_t>(cur & op); break;
    }
    result = value;
    return true;
}

int32_t __cdecl Plan(int32_t id, int32_t value, int32_t p3, int32_t p4,
                     PH_HouseOrder* out)
{
    if (!out) return 0;
    PH_HouseOrder order{0, 0, 0};
    switch (id) {
    case 606:
        // EditAngerNode: selector=value (>=-1), operation=p3 (0..11), operand=p4.
        if (value < -1 || !ValidOperation(p3, p4)) return 0;
        order = PH_HouseOrder{value, p3, p4};
        break;
    case 607:
        // ClearAngerNode: same selector rule, operation and operand forced to 0.
        if (value < -1) return 0;
        order = PH_HouseOrder{value, 0, 0};
        break;
    case 608:
        // SetForceEnemy: p3 >= -2 (including -2 and -1).
        if (p3 < -2) return 0;
        order = PH_HouseOrder{p3, 0, 0};
        break;
    case 609:
        // SetFreeRadar: only 1..3 have distinct states; everything else is 0.
        order = PH_HouseOrder{(p3 >= 1 && p3 <= 3) ? p3 : 0, 0, 0};
        break;
    case 610:
        // SetTeamDelay: negative values select the default (-1).
        order = PH_HouseOrder{p3 >= 0 ? p3 : -1, 0, 0};
        break;
    default:
        return 0;
    }
    *out = order;
    return 1;
}

int32_t __cdecl Edit(int32_t current, int32_t operation, int32_t operand,
                     int32_t* result)
{
    if (!result) return 0;
    int32_t value = 0;
    if (!ApplyOperation(current, operation, operand, value)) return 0;
    *result = value;
    return 1;
}
}

extern "C" const PhobosHouseActionsV1* PhobosHouseActionsAPI()
{
    static const PhobosHouseActionsV1 table{
        sizeof(PhobosHouseActionsV1), 1, Plan, Edit};
    return &table;
}
