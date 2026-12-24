// SPDX-License-Identifier: GPL-3.0-or-later
{
    using namespace PhobosClient;
    int variant=0;
    YR_SidebarConfigV2 options{"",&variant,[](void* p,uint32_t layer,const char* section,const char* name,
        char* dest,uint32_t cap)->int32_t {
        const int mode=*static_cast<int*>(p);
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey")) {
            const int key=!strcmp(name,"Display Damage Numbers") ? 90 :
                !strcmp(name,"Toggle Designator Range") ? 91 :
                !strcmp(name,"Toggle Digital Display") ? (mode==2 ? 91 : 348) : 0;
            return std::snprintf(dest,cap,"%d",key);
        }
        if (layer==YR_INI_PLAYER && !strcmp(section,"Phobos") && !strcmp(name,"ShowDesignatorRange"))
            return std::snprintf(dest,cap,"true");
        if (layer==YR_INI_RULES && !strcmp(section,"GlobalControls") && !strcmp(name,"DamageNumbersEnabled") && mode)
            return std::snprintf(dest,cap,"yes");
        if (layer==YR_INI_MAP && !strcmp(section,"GlobalControls") && !strcmp(name,"ToggleDigitalDisplayKeyEnabled") && mode==3)
            return std::snprintf(dest,cap,"no");
        return 0;
    },nullptr};
    Switches flags;
    flags.bind(options);
    constexpr auto all=Damage|Range|Digital;
    const auto press=[&](unsigned key,uint8_t ready=7) {
        ans={sizeof(ans)};
        return flags.press(ev,key,ready,ans);
    };
    Verify(flags.enabled(Range) && !flags.enabled(Digital) && !flags.enabled(Damage),"local initial options");
    Verify(press(90)==YR_B_PASS && press(91,Digital)==YR_B_PASS,"disabled or missing renderer");
    Verify(press(91)==YR_B_SET && ans.value==YR_B_REPLACE && !ans.selection && !ans.count &&
        !flags.enabled(Range),"toggle range without selection side effects");
    Verify(press(92)==YR_B_PASS && press(348)==YR_B_SET && flags.enabled(Digital),"digital modifier required");
    flags.reset();
    Verify(flags.enabled(Range) && !flags.enabled(Digital),"scenario reset restores player choices");
    variant=1;flags.bind(options);
    static int notes=0;
    k.localized=[](const char* id)->const uint16_t* {
        static const uint16_t text[]={'O','N',0};
        return !strcmp(id,"MSG:DisplayDamageOn") ? text : nullptr;
    };
    k.message=[](const uint16_t* msg,uint32_t n,int32_t ticks)->int32_t {
        if (n==2 && ticks==90 && msg[1]=='N') ++notes;
        return 1;
    };
    notes=0;ev.type_index=sizeof(k);
    Verify(press(90,all)==YR_B_SET && flags.enabled(Damage) && notes==1,"local damage feedback");
    Verify(press(90)==YR_B_SET && !flags.enabled(Damage) && notes==1,"missing translation still toggles");
    ev.type_index=sizeof(k)-1;
    Verify(press(90)==YR_B_SET && notes==1,"no message through short tail");
    variant=2;flags.bind(options);
    Verify(press(91)==YR_B_PASS && flags.enabled(Range) && !flags.enabled(Digital),"conflicting display hotkeys");
    variant=3;flags.bind(options);
    Verify(press(348)==YR_B_PASS,"map disables digital shortcut");
    // Real service path with no display providers installed.
    hud.input_options(&options,"Phobos",&input,sizeof(input));
    k.key=90;ev.type_index=sizeof(k);
    const auto beforeKey=word(module.user);
    Verify(pick(YR_B_KEY)==-1 && notes==1 && word(module.user)==beforeKey,"absent display leaves key and digest intact");
}
