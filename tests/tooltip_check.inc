// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckTooltips(const PhobosTooltipV1& tips)
{
    Verify(tips.struct_size >= sizeof(PhobosCargoTipsV1) && tips.configure && tips.format && tips.keys, "tooltip ABI");
    static_assert(PHOBOS_TOOLTIP_V1_BASE_SIZE == 32 && sizeof(PhobosTipOptions) == 416);
    Verify(tips.blur_size && tips.blur_rgb565, "tooltip optional blur API");
    struct Prefs {
        bool enable, descriptions;
        const char* blur = "";
        const char* global = "";
        const char* side = "";
    } prefs{true,true};
    const YR_SidebarConfigV2 cfg{"GDI",&prefs,
        [](void* state,uint32_t source,const char* section,const char* key,char* out,uint32_t n) -> int32_t {
            const auto& p = *static_cast<Prefs*>(state);
            const char* s = "";
            if (source == YR_INI_UI && !strcmp(section,"ToolTips")) {
                if (!strcmp(key,"ExtendedToolTips")) s = p.enable ? "yes" : "no";
                if (!strcmp(key,"AnchoredToolTips")) s = "yes";
                if (!strcmp(key,"CostLabel")) s = "TXT_MINE";
                if (!strcmp(key,"TimeLabel")) s = "<none>";
                if (!strcmp(key,"MaxWidth")) s = "280";
            }
            if (source == YR_INI_PLAYER && !strcmp(key,"ToolTipDescriptions")) s = p.descriptions ? "1" : "0";
            if (source == YR_INI_PLAYER && !strcmp(section,"Phobos") && !strcmp(key,"ToolTipBlur")) s = p.blur;
            if (source == YR_INI_RULES) {
                if (!strcmp(key,"ToolTip.Background.BlurSize")) s = !strcmp(section,"GDI") ? p.side : p.global;
                if (!strcmp(key,"UIDescription")) s = "TXT_INFO";
                if (!strcmp(key,"UIDescription.Unbuildable")) s = "TXT_LOCKED";
                if (!strcmp(key,"ToolTip.Background.Opacity")) s = !strcmp(section,"GDI") ? "75" : "100";
                if (!strcmp(key,"ToolTip.Background.Color")) s = "1, 2, 3";
            }
            if (source == YR_INI_MAP && !strcmp(key,"UIDescription")) s = "<none>";
            return std::snprintf(out,n,"%s",s);
        }, Localize};
    const auto& full=reinterpret_cast<const PhobosCargoTipsV1&>(tips);
    Verify(full.cargo && !full.cargo(nullptr,nullptr),"invalid cargo tooltip reader");
    const YR_SidebarConfigV2 cargoCfg{"GDI",&prefs,
        [](void* state,uint32_t source,const char* section,const char* key,char* out,uint32_t n) -> int32_t {
            const char* v="";
            if (source==YR_INI_PLAYER && !strcmp(section,"Phobos") && !strcmp(key,"ToolTip.Cargo"))
                v=static_cast<Prefs*>(state)->enable ? "" : "no";
            if (source==YR_INI_RULES && !strcmp(section,"LIFT")) v="yes";
            if (source==YR_INI_MAP && !strcmp(section,"LIFT") && !strcmp(key,"HideCargoToolTip.Transport")) v="no";
            if (source==YR_INI_MAP && !strcmp(section,"TANK") && !strcmp(key,"HideCargoToolTip.Transport")) v="true";
            return std::snprintf(out,n,"%s",v);
        },Localize};
    Verify(full.cargo(&cargoCfg,nullptr)==PH_TIP_CARGO_ON &&
        full.cargo(&cargoCfg,"LIFT")==PH_TIP_HIDE_PASSENGER &&
        full.cargo(&cargoCfg,"TANK")==PH_TIP_HIDE_TRANSPORT && !full.cargo(&cargoCfg,"GI"),
        "carryall tooltip defaults and independent map overrides");
    prefs.enable=false;
    Verify(!full.cargo(&cargoCfg,nullptr),"player disabled cargo tooltip");
    prefs.enable=true;
    prefs.global = "2";
    Verify(!tips.blur_size(&cfg), "tooltip blur defaults off");
    prefs.blur = "True";
    Verify(tips.blur_size(&cfg) == 2, "tooltip global blur");
    prefs.side = "0.75";
    Verify(tips.blur_size(&cfg) == 0.75f, "tooltip fractional side blur");
    prefs.side = "0";
    Verify(!tips.blur_size(&cfg), "tooltip side can disable blur");
    prefs.side = "nan";
    Verify(tips.blur_size(&cfg) == 2, "tooltip nonfinite side inherits");
    prefs.side = "1.2x";
    Verify(tips.blur_size(&cfg) == 2, "tooltip malformed side inherits");
    prefs.side = "400";
    Verify(tips.blur_size(&cfg) == 64, "tooltip blur cap");
    uint16_t impulse[5]{0x1234,0,0x07e0,0,0x1234};
    uint16_t* row = impulse + 1;
    tips.blur_rgb565(row,3,1,2,1);
    tips.blur_rgb565(row,3,1,4,0);
    Verify(row[1] == 0x07e0 && !row[0] && !row[2], "tooltip invalid pitch and zero blur");
    tips.blur_rgb565(row,3,1,4,0.75f);
    Verify(row[0] == (21<<5) && row[1] == row[0] && row[2] == row[0] &&
        row[-1] == 0x1234 && row[3] == 0x1234, "tooltip narrow RGB565 blur");
    uint16_t block[12]{0xffff,0,0,0xaaaa,0xffff,0,0,0xbbbb,0xffff,0,0,0xcccc};
    tips.blur_rgb565(block,3,3,4,0.75f);
    Verify(block[0] == ((21<<11)|(42<<5)|21) && block[1] == ((10<<11)|(21<<5)|10) &&
        block[2] == 0 && block[3] == 0xaaaa && block[7] == 0xbbbb && block[11] == 0xcccc,
        "tooltip edge replication and untouched row padding");
    uint16_t column[]{0,0xaaaa,0x07e0,0xbbbb,0,0xcccc};
    tips.blur_rgb565(column,1,3,2,0.75f);
    Verify(column[0] == (21<<5) && column[2] == column[0] && column[4] == column[0] &&
        column[1] == 0xaaaa && column[3] == 0xbbbb && column[5] == 0xcccc, "tooltip vertical stride");
    tips.blur_rgb565(column,1,3,2,64);
    Verify(column[0] == (21<<5) && column[4] == column[0], "uniform tint stable below kernel size");
    uint16_t longRow[135]{};
    longRow[67] = 0x07e0;
    tips.blur_rgb565(longRow,135,1,135,0.75f);
    Verify(!longRow[65] && longRow[66] == (21<<5) && longRow[67] == longRow[66] &&
        longRow[68] == longRow[66] && !longRow[69], "tooltip outgoing pixels survive ring wrap");
    PhobosTipKeys keys{};
    tips.keys(&cfg,YR_INI_RULES,"A",&keys);
    Verify(!strcmp(keys.normal,"TXT_INFO") && !strcmp(keys.unbuildable,"TXT_LOCKED"), "tooltip type keys");
    tips.keys(&cfg,YR_INI_MAP,"A",&keys);
    Verify(!strcmp(keys.normal,"<none>") && !strcmp(keys.unbuildable,"TXT_LOCKED"), "map clear and inherit");
    PhobosTipOptions o{};
    tips.configure(&cfg,&o);
    Verify(o.enabled && o.descriptions && o.anchored && o.max_width == 280 && o.opacity == 75 &&
        o.rgb == 0x010203, "tooltip options and side override");
    wchar_t text[512]{};
    PhobosTipValues v{L"Factory",L"100%\nInfo",L"Locked",0,800,15,-30,2,42,1};
    auto render = [&] { tips.format(&o,&v,text,512); };
    render();
    Verify(!wcscmp(text,L"Factory\nM%800 \u231a00:03 \u26a1-30\n100%\nInfo\nLocked"), "production tip");
    v.locked = 0;
    v.ticks = 900;
    v.power = 120;
    o.realtime = 1;
    render();
    Verify(wcsstr(text,L"00:30 \u26a1+120") && !wcsstr(text,L"Locked"), "game speed and power");
    v.special = 1;
    v.price = 50;
    v.ticks = 42;
    o.adaptive = 1;
    render();
    Verify(!wcscmp(text,L"Factory\n+M%50 \u231a00:01\n100%\nInfo"), "reward and recharge");
    prefs.descriptions = false;
    tips.configure(&cfg,&o);
    v.price = INT_MIN;
    v.ticks = 0;
    render();
    Verify(!o.anchored && !wcscmp(text,L"Factory\nM%2147483648"), "disabled descriptions and signed range");
    prefs.enable = false;
    tips.configure(&cfg,&o);
    render();
    Verify(!wcscmp(text,L"Factory"), "disabled extension");
    wchar_t tiny[4]{0,0,0,L'!'};
    tips.format(&o,&v,tiny,3);
    Verify(!wcscmp(tiny,L"Fa") && tiny[3] == L'!', "bounded tooltip text");
}
