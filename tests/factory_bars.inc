// SPDX-License-Identifier: GPL-3.0-or-later
// Included after the standalone fixture's Verify().
namespace {
struct FactoryKeys {
    const char* enabled{};
    const char* visibility{};
    const char* pips{};
    const char* offset{};
    const char* shape{};
};
struct FactorySettings {
    FactoryKeys rules;
    FactoryKeys map;
};
int32_t __cdecl FactoryRead(void* context, uint32_t source, const char* section, const char* key,
    char* dest, uint32_t n)
{
    const auto& settings = *static_cast<FactorySettings*>(context);
    const char* value = "";
    if (source == YR_INI_RULES || source == YR_INI_MAP) {
        const auto& layer = source == YR_INI_RULES ? settings.rules : settings.map;
        if (section && !strcmp(section,"AudioVisual")) {
            if (!strcmp(key,"FactoryProgressDisplay")) value = layer.enabled;
            else if (!strcmp(key,"FactoryProgressDisplay.VisibleToHouses")) value = layer.visibility;
            else if (!strcmp(key,"FactoryProgressDisplay.Pips")) value = layer.pips;
            else if (!strcmp(key,"FactoryProgressDisplay.Offset")) value = layer.offset;
            else if (!strcmp(key,"ProgressDisplay.Buildings.PipsShape")) value = layer.shape;
        }
    }
    return std::snprintf(dest,n,"%s",value ? value : "");
}
}

static void CheckFactoryBars(const YR_FactoryBarsV1& api)
{
    Verify(api.configure != nullptr, "factory bars configure ABI");
    YR_FactoryStyleV1 style{};
    api.configure(nullptr,&style);
    Verify(!style.enabled && style.visibility == 7 && !style.x && !style.y && style.frame == 3 &&
        !strcmp(style.shape,"pips.shp"), "factory bars defaults");
    api.configure(nullptr,nullptr);
    FactorySettings settings;
    YR_SidebarConfigV2 cfg{"GDI",&settings,FactoryRead,nullptr};
    api.configure(&cfg,&style);
    Verify(!style.enabled && style.visibility == 7 && !style.x && !style.y && style.frame == 3 &&
        !strcmp(style.shape,"pips.shp"), "factory bars missing values");

    settings.rules = {"Y"," team, ENEMY , owner ","17 trailing","-12 , 34","custom"};
    api.configure(&cfg,&style);
    Verify(style.enabled && style.visibility == 7 && style.frame == 17 && style.x == -12 &&
        style.y == 34 && !strcmp(style.shape,"custom.shp"), "factory bars rules values");

    settings.map = {"F"," all ","-1","7, -8","second.custom.SHP"};
    api.configure(&cfg,&style);
    Verify(!style.enabled && style.visibility == 7 && style.frame == -1 && style.x == 7 &&
        style.y == -8 && !_stricmp(style.shape,"second.custom.SHP"), "factory bars map overrides");

    char longShape[128]{};
    std::memset(longShape,'x',124);
    settings.map = {"maybe","owner, invalid","999999999999999999999","x, 2","x"};
    settings.map.shape = longShape;
    api.configure(&cfg,&style);
    Verify(style.enabled && style.visibility == 7 && style.frame == 17 && style.x == -12 &&
        style.y == 34 && !strcmp(style.shape,"custom.shp"), "factory bars rejected overrides keep rules");

    settings = {};
    settings.rules = {"true","observer, allies","0","2147483647, -2147483648","NONE"};
    api.configure(&cfg,&style);
    Verify(style.enabled && style.visibility == 3 && !style.frame && style.x == INT_MAX &&
        style.y == INT_MIN && !strcmp(style.shape,"pips.shp"), "factory bars native spellings and limits");

    settings = {};
    settings.rules.enabled = "yes";
    settings.rules.visibility = "all";
    settings.rules.offset = "2147483648, 1";
    api.configure(&cfg,&style);
    Verify(style.enabled && style.visibility == 7 && !style.x && !style.y,
        "factory bars offset overflow does not replace previous value");

    settings = {};
    settings.rules.enabled = "yes";
    settings.rules.pips = "10h";
    api.configure(&cfg,&style);
    Verify(style.frame == 16, "factory bars hexadecimal suffix");
    settings.rules.pips = "$12";
    api.configure(&cfg,&style);
    Verify(style.frame == 12, "factory bars dollar prefix");
}
