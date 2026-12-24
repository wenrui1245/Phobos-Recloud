// SPDX-License-Identifier: GPL-3.0-or-later
// Unit/Hooks.Harvester.cpp: each slot truncates base and purifier separately.
// No storage or credit mutation here. Only the host may settle this offer.
int32_t __cdecl QuickCash(void* user,const YR_QuickQuoteV1* q,YR_QuickCashV1* answer) noexcept {
    if (!user || !q || q->struct_size<sizeof(*q) || !answer || answer->struct_size<sizeof(*answer) ||
        !q->vehicle.registration || !q->dock.registration || !q->vehicle.generation ||
        q->vehicle.generation!=q->dock.generation || q->vehicle.kind!=YR_TECHNO_UNIT ||
        q->dock.kind!=YR_TECHNO_BUILDING || !std::isfinite(q->multiplier) || q->multiplier<0. ||
        q->multiplier>std::numeric_limits<float>::max()) return 0;
    YR_QuickCashV1 staged{sizeof(staged)};
    int64_t total=0;
    // All four ABI slots can be nonempty. No per-tick scan or allocation.
    for (int i=0;i<4;++i) {
        const float amount=q->amount[i];
        const int price=q->price[i];
        if (!std::isfinite(amount) || amount<0 || price<0) return 0;
        if (!amount) continue;
        const double base=amount*float(price);
        // Legacy PurifierBonus and Storage amounts are both float. Keep
        // both roundings before integer truncation (e.g. 0.7f * 10).
        const float purified=amount*float(q->multiplier);
        const float extra=purified*float(price);
        if (!(base<2147483648.) || !(extra<2147483648.)) return 0;
        const int64_t value=int64_t(base)+int64_t(extra);
        total+=value;
        if (total>INT_MAX || total+q->credits>INT_MAX) return 0;
        staged.cash[i]=int(value);
    }
    *answer=staged;
    return 1;
}
