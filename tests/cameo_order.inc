// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckCameoOrder(const PhobosCameoOrderV1& api)
{
    Verify(api.struct_size >= sizeof(api) && api.by_name && api.read && api.priority && api.name,
        "cameo order ABI");
    struct Inputs {
        const char* byName;
        const char* priority;
        const char* houses;
    } inputs{"","",""};
    const YR_SidebarConfigV2 config{"GDI",&inputs,
        [](void* context, uint32_t source, const char* section, const char* key, char* output, uint32_t size) -> int32_t {
            const auto& opts = *static_cast<const Inputs*>(context);
            const bool map = source == YR_INI_MAP;
            const char* value = "";
            if (!strcmp(section,"General") && !strcmp(key,"SortCameoByName")) value = map ? opts.byName : "yes";
            if (!strcmp(section,"POWER")) {
                if (!strcmp(key,"CameoPriority")) value = map ? opts.priority : "-7";
                if (!strcmp(key,"CameoPriority.Houses")) value = map ? opts.houses : "Americans, China , BadID, OutOfRange";
            }
            return std::snprintf(output,size,"%s",value);
        }, nullptr};
    auto read = [&](const char* section) {
        PhobosCameoKeyV1 result{};
        api.read(&config,section,[](const char* country) -> int32_t {
            if (!_stricmp(country,"Americans")) return 0;
            if (!_stricmp(country,"China")) return 31;
            if (!_stricmp(country,"OutOfRange")) return 32;
            return -1;
        },&result);
        return result;
    };
    auto power = read("POWER");
    const auto other = read("SPECIAL");
    Verify(power.priority == -7 && power.houses == 0x80000001u && !other.priority && !other.houses,
        "country bits, whitespace and missing values");
    Verify(api.priority(power,other,31) < 0 && api.priority(other,power,0) > 0 &&
        api.priority(power,other,1) > 0 && api.priority(power,other,-1) > 0 &&
        api.priority(power,other,32) > 0 && !api.priority(power,power,31),
        "viewer-specific priority precedes numeric priority and ties defer");
    Verify(api.priority({INT32_MIN,1},{INT32_MAX,1},0) > 0 &&
        api.priority({INT32_MAX,1},{INT32_MIN,1},0) < 0,"extreme priorities do not overflow");
    Verify(api.by_name(&config) && !api.by_name(nullptr) && api.name("Alpha","alpha") < 0 &&
        !api.name("Alpha","Alpha"),"author Name before localized UIName");
    inputs = {"No","2147483648","<none>"};
    power = read("POWER");
    Verify(!api.by_name(&config) && power.priority == -7 && !power.houses,
        "map overrides and invalid integer fallback");
    inputs = {"f","FFFFFFFFh","China"};
    Verify(!api.by_name(&config) && read("POWER").priority == -1,"Phobos boolean and signed hex");
    inputs = {"","$9","China"};
    power = read("POWER");
    Verify(power.priority == 9 && power.houses == 0x80000000u,"map replaces per-type priority and countries");
}
