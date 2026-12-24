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
    Verify(api.struct_size>=sizeof(YR_ProgressBarsV1),"progress optional tail present");
    const auto progress=reinterpret_cast<const YR_ProgressBarsV1&>(api).style;
    Verify(progress!=nullptr,"progress style callback");
    YR_SidebarConfigV2 input{};
    input.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t size)->int32_t {
        const char* value="";
        if (strcmp(section,"AudioVisual")) return 0;
        if (layer==YR_INI_RULES) {
            if (!strcmp(key,"InvulnerableDisplay") || !strcmp(key,"MainSWProgressDisplay") ||
                !strcmp(key,"TemporalLifeDisplay")) value="yes";
            if (!strcmp(key,"InvulnerableDisplay.Buildings.Pips")) value="8,9";
            if (!strcmp(key,"InvulnerableDisplay.Others.Pips")) value="10,11";
            if (!strcmp(key,"ProgressDisplay.Buildings.PipsShape")) value="tower";
            if (!strcmp(key,"ProgressDisplay.Others.PipsShape")) value="mobile.shp";
            if (!strcmp(key,"TemporalLifeDisplay.Others.Offset")) value="-2,5";
        } else if (layer==YR_INI_MAP) {
            if (!strcmp(key,"InvulnerableDisplay.Buildings.Pips")) value="12,13";
            if (!strcmp(key,"InvulnerableDisplay.Others.Pips")) value="x,14";
            if (!strcmp(key,"MainSWProgressDisplay")) value="no";
            if (!strcmp(key,"TemporalLifeDisplay.Buildings.Pips")) value="15";
        }
        return std::snprintf(out,size,"%s",value);
    };
    constexpr int defaults[]={0,5,17,18,5,4,17,5};
    constexpr int frames[]={0,5,10,11,12,13,17,15};
    for (int k=YR_PROGRESS_SUPER;k<=YR_PROGRESS_BUILDING_TEMPORAL;++k) {
        YR_FactoryStyleV1 bar{};
        progress(nullptr,k,&bar);
        Verify(!bar.enabled && bar.visibility==7 && bar.frame==defaults[k] &&
            !strcmp(bar.shape,"pips.shp"),"legacy progress defaults");
        progress(&input,k,&bar);
        const bool mobile=k==YR_PROGRESS_UNIT_FORCE || k==YR_PROGRESS_UNIT_IRON || k==YR_PROGRESS_UNIT_TEMPORAL;
        Verify(bar.enabled==(k!=YR_PROGRESS_SUPER) && bar.frame==frames[k] &&
            !strcmp(bar.shape,mobile ? "mobile.shp":"tower.shp") &&
            bar.x==(k==YR_PROGRESS_UNIT_TEMPORAL ? -2:0) && bar.y==(k==YR_PROGRESS_UNIT_TEMPORAL ? 5:0),
            "separate progress styles, map precedence, invalid pair retains both rule frames");
    }
    YR_FactoryStyleV1 unknown{};unknown.enabled=1;
    progress(&input,YR_PROGRESS_BUILDING_TEMPORAL+1,&unknown);
    Verify(!unknown.enabled && !unknown.shape[0],"unknown progress clears output");
    progress(&input,YR_PROGRESS_UNIT_FORCE,nullptr);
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

    // X171: observers bypass the house mask in the native overlay only.
    settings={};
    settings.rules={"yes","self"};
    api.configure(&cfg,&style);
    Verify(style.enabled && style.visibility==1,"yard progress self");
    settings.map.visibility="observer";
    api.configure(&cfg,&style);
    Verify(style.enabled && !style.visibility,"yard progress no ordinary viewer");
    settings.map.visibility=" Allies, observer ";
    api.configure(&cfg,&style);
    Verify(style.enabled && style.visibility==3,"yard progress allies include owner");
    settings.map.visibility="enemies";
    api.configure(&cfg,&style);
    Verify(style.enabled && style.visibility==4,"yard progress enemies exclude owner");
    settings.map.visibility="owner,,enemies";
    api.configure(&cfg,&style);
    Verify(style.enabled && style.visibility==1,"invalid map list preserves owner");
    settings.map={"no","all"};
    api.configure(&cfg,&style);
    Verify(!style.enabled && style.visibility==7,"visibility never enables missing progress");
}
