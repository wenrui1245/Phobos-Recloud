// SPDX-License-Identifier: GPL-3.0-or-later
// Included after the standalone fixture's Verify().
static void CheckSelectedExtra(const PhobosSelectedV1& api)
{
    Verify(api.details != nullptr, "selection details service tail");
    const YR_SidebarConfigV2 cfg{"GDI",nullptr,
        [](void*, uint32_t source, const char* section, const char* key, char* out, uint32_t n) -> int32_t {
            const char* v = "";
            if (source == YR_INI_RULES && !strcmp(section,"TEST")) {
                if (!strcmp(key,"SelectedInfo.UpperType")) v = "Tiberium";
                if (!strcmp(key,"SelectedInfo.UpperIndex")) v = "2";
                if (!strcmp(key,"SelectedInfo.UpperDivisor")) v = "0";
                if (!strcmp(key,"SelectedInfo.UpperColor")) v = "0,0,0";
                if (!strcmp(key,"SelectedInfo.BelowType")) v = "FactoryProcess";
                if (!strcmp(key,"SelectedInfo.BelowIndex")) v = "-1";
                if (!strcmp(key,"SelectedInfo.CameoType")) v = "Spawns";
                if (!strcmp(key,"SelectedInfo.CameoIndex")) v = "1";
                if (!strcmp(key,"GroupAs")) v = "UnitGroup";
            }
            if (source == PH_SELECTED_ART && !strcmp(key,"CameoPCX.SelectedInfo"))
                v = !strcmp(section,"ART") ? "special.PCX" : "../outside.pcx";
            return std::snprintf(out,n,"%s",v);
        },nullptr};
    PhobosSelectedDetails d{};
    api.details(&cfg,"TEST","ART",&d);
    Verify(!strcmp(d.fields.group,"UNITGROUP") && d.fields.upper.value == PH_VALUE_STORAGE &&
        d.fields.upper.color == 0 && d.fields.upper.divisor == 1 && d.upperIndex == 2 &&
        d.fields.below.value == PH_VALUE_FACTORY && d.belowIndex == 0 &&
        d.cameoValue == PH_VALUE_SPAWNS && d.cameoIndex == 1 && !strcmp(d.selectedPCX,"special.PCX"),
        "selection indexed values, divisor and distinct art section");
    api.details(&cfg,"MISSING","INVALID",&d);
    Verify(!*d.selectedPCX && d.fields.upper.value == PH_VALUE_NONE && d.fields.upper.color == 0x9999ff &&
        d.fields.below.value == PH_VALUE_HP && d.cameoValue == PH_VALUE_AMMO &&
        !d.upperIndex && !d.belowIndex && !d.cameoIndex, "selection defaults and rejected path");
    PhobosSelectedOptions o{1,0,10};
    PhobosSelectedView v{1920,1080,41,17,200,0,354,1,1,1,60,18};
    PhobosSelectedLayout l{};
    auto refresh = [&]() { api.layout(&o,&v,&l); };
    auto hit = [&](int x,int y) { return api.hit(&v,&l,x,y); };
    refresh();
    Verify(l.grouped && l.first == 7 && l.visible == 10 && l.lastStart == 7 &&
        hit(599,l.bottom-22) == PH_CAMEO+9 && hit(600,l.bottom-22) == PH_OUTSIDE &&
        hit(l.toggleX+24,l.bottom-10) == PH_LEFT && hit(l.toggleX+36,l.bottom-10) == PH_RIGHT &&
        hit(l.protocolX,l.protocolY) == PH_PROTOCOL && hit(l.protocolX+60,l.protocolY) == PH_OUTSIDE,
        "selection grouped scrolling, protocol and exclusive right edge");
    o.expand = 1;
    refresh();
    Verify(!l.grouped && l.first == 31 && api.pick(4,9,1) == -1 && api.pick(4,9,0) == 1 &&
        api.pick(0,9,0) == -1, "expanded and shift group selection");
    o.expand = 0;
    v.groups = 1;
    v.width = 480;
    refresh();
    Verify(!l.grouped && l.visible == 5 && l.extra == 0 && l.first == 36 && l.width <= 330,
        "single group expands and narrow layout fits");
    v.width = 1920;
    v.selected = v.groups = 0;
    v.observer = 1;
    refresh();
    Verify(l.height == 21 && !l.panel && !l.multi && l.protocolX < 0 &&
        hit(8,l.bottom-22) == PH_OUTSIDE, "observer empty selection only shows footer");
    v.selected = 1;
    refresh();
    Verify(l.panel && !l.multi && l.first == 0 && l.visible == 0 && l.protocolX < 0,
        "observer single selection without protocol");
    o.enabled = 0;
    refresh();
    Verify(l.width == 17 && l.height == 21 && hit(3,l.bottom-10) == PH_TOGGLE &&
        hit(17,l.bottom-10) == PH_OUTSIDE, "collapsed panel excludes stale hits");
    v.height = 100;
    refresh();
    Verify(!l.width && !l.height && hit(0,0) == PH_OUTSIDE, "no room, no panel");
}
