// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Mix Misc/Hooks.UI.cpp, StripClass_OperatorLessThan hooks.
#include "cameo_order_api.h"
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace PhobosSimulation {void StageMeal(const YR_SidebarConfigV2*,const char*) noexcept;}

namespace {
bool ReadKey(const YR_SidebarConfigV2& cfg, uint32_t source, const char* section, const char* key,
    char* text, uint32_t size)
{
    if (!cfg.read || !section || !*section) return false;
    const int length = cfg.read(cfg.context,source,section,key,text,size);
    if (length <= 0 || uint32_t(length) >= size) return false;
    text[length] = 0;
    return true;
}

int32_t __cdecl ByName(const YR_SidebarConfigV2* cfg)
{
    PhobosSimulation::StageMeal(nullptr,nullptr);
    if (!cfg) return 0;
    char text[32];
    for (const auto source : {YR_INI_MAP, YR_INI_RULES}) {
        if (!ReadKey(*cfg,source,"General","SortCameoByName",text,sizeof(text))) continue;
        switch (*text) {
            case '1': case 'Y': case 'y': case 'T': case 't': return 1;
            case '0': case 'N': case 'n': case 'F': case 'f': return 0;
        }
    }
    return 0;
}

void __cdecl Read(const YR_SidebarConfigV2* cfg, const char* section, PhobosCameoCountry resolve, PhobosCameoKeyV1* out)
{
    PhobosSimulation::StageMeal(out ? cfg : nullptr,section);
    if (!out) return;
    *out = {};
    if (!cfg) return;
    char text[4096];
    for (const auto source : {YR_INI_MAP, YR_INI_RULES}) {
        if (!ReadKey(*cfg,source,section,"CameoPriority",text,sizeof(text))) continue;
        char* end = nullptr;
        errno = 0;
        // Phobos Parser<int> accepts $-prefixed decimal and h-suffixed hex.
        const char* number = text + (*text == '$');
        const size_t length = std::strlen(number);
        const bool hex = number == text && length && (number[length-1] == 'h' || number[length-1] == 'H');
        const auto value = std::strtoll(number,&end,hex ? 16 : 10);
        if (end == number || end != number + length - int(hex) || errno == ERANGE ||
            value < INT32_MIN || value > (hex ? int64_t(UINT32_MAX) : int64_t(INT32_MAX))) continue;
        out->priority = int32_t(value);
        break;
    }
    if (!resolve) return;
    if (!ReadKey(*cfg,YR_INI_MAP,section,"CameoPriority.Houses",text,sizeof(text)) &&
        !ReadKey(*cfg,YR_INI_RULES,section,"CameoPriority.Houses",text,sizeof(text))) return;
    // Only an explicitly configured country list is tokenized, once per
    // definition during scenario setup. Never resolve names in comparisons.
    char* context = nullptr;
    for (char* token = strtok_s(text,",",&context); token; token = strtok_s(nullptr,",",&context)) {
        token += std::strspn(token," \t");
        auto length = std::strlen(token);
        while (length && (token[length-1] == ' ' || token[length-1] == '\t')) token[--length] = 0;
        if (!length) continue;
        const auto index = uint32_t(resolve(token));
        if (index < 32) out->houses |= uint32_t(1) << index;
    }
}

int32_t __cdecl Priority(PhobosCameoKeyV1 left, PhobosCameoKeyV1 right, int32_t country)
{
    const auto bit = uint32_t(country) < 32 ? uint32_t(1) << country : 0u;
    if ((left.houses ^ right.houses) & bit) return (left.houses & bit) ? -1 : 1;
    return int32_t(left.priority < right.priority) - int32_t(left.priority > right.priority);
}

int32_t __cdecl Name(const char* left, const char* right)
{
    return std::strcmp(left ? left : "", right ? right : "");
}
}

extern "C" const void* PhobosCameoOrderAPI()
{
    static const PhobosCameoOrderV1 api{sizeof(api),ByName,Read,Priority,Name};
    return &api;
}
extern "C" uint32_t PhobosCameoOrderAPISize() { return sizeof(PhobosCameoOrderV1); }
