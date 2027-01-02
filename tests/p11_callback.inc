// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 e{sizeof(e),YR_B_CAMEO};
    YR_BReplyV1 r{sizeof(r)};
    const auto send=[&] {r={sizeof(r)};return visual[YR_B_CAMEO](module.user,&e,&r);};
    Verify(visual[YR_B_CAMEO] && send()==YR_B_SET && r.value==1 && !r.count &&
        !strcmp(r.shape_file,"empty.pcx"),"P11 missing icon via registered callback");
    e.kind=2;e.position={1,1,0};
    Verify(send()==YR_B_SET && r.count==4 && !strcmp(r.shape_file,"gray.shp"),"P11 locked overlay");
    e.position.y=0;
    Verify(send()==YR_B_SET && r.count==3,"P11 other grey overlay");
    e.kind=4;
    Verify(send()==YR_B_PASS,"P11 no owned count furnished");
    // Exercise the independent box path with no AE service. The shared
    // voxel test counts every layer read on its own provider.
    const auto layersBefore=layerReads;
    auto savedLayers=ops.effect_layer;
    ops.effect_layer=nullptr;
    static int boxes;
    boxes=0;
    YR_BVisibleArtV1 board{sizeof(board)};
    board.stamp=[](const YR_BLocalShapeV1* item)->int32_t {
        if (item && !strcmp(item->image,"chosen.shp")) ++boxes;
        return 1;
    };
    e={sizeof(e),YR_B_VISIBLE_ART};e.kind=YR_B_MARKER_SELECTED|YR_B_MARKER_OWN;
    e.actor={19,51,19,YR_TECHNO_UNIT};e.data.visible_art=&board;
    Verify(air[25](module.user,&e,nullptr)==YR_B_PASS && boxes==1,"U012 selected through existing visible art");
    e.actor.generation=20;
    Verify(air[25](module.user,&e,nullptr)==YR_B_PASS && boxes==1,"U012 expired view");
    ops.effect_layer=savedLayers;
    Verify(layerReads==layersBefore,"U012 independent of effect layer enumeration");
    static int tiles;
    tiles=0;
    YR_BRenderV1 canvas{640,480};
    canvas.blend=[](const YR_BRasterV1* row)->int32_t {
        if (row && row->width==19 && row->height==9 && row->count==171 && row->pixels) ++tiles;
        return 1;
    };
    e={sizeof(e),YR_B_MARKER};
    e.kind=YR_B_MARKER_AFTER;e.actor={19,51,19,YR_TECHNO_UNIT};e.position={110,130,0};
    auto& m=e.data.marker;
    m.render=&canvas;m.flags=YR_B_MARKER_SELECTED|YR_B_MARKER_OWN|YR_B_MARKER_NATIVE;
    m.strength=16;m.maximum=30;
    m.measure=[](int kind,int slot,int* n,int* max)->int32_t {
        if (kind!=PH_VALUE_AMMO || slot!=0) return 0;
        *n=2;*max=4;return 1;
    };
    const auto prior=word(module.user);
    Verify(air[21](module.user,&e,nullptr)==YR_B_PASS && !tiles,"U005 old marker ignores details tail");
    m.flags|=YR_B_MARKER_DETAILS;
    Verify(air[21](module.user,&e,nullptr)==YR_B_PASS && tiles==1 &&
        prior==word(module.user),"U005 actual marker registration, no simulation write");
    auto press=[&](uint32_t mods){
        YR_BEventV1 key{sizeof(key),YR_B_KEY};
        key.owner={1,2,19};
        key.data.input.key=74;key.data.input.modifiers=mods;
        YR_BReplyV1 answer{sizeof(answer)};
        answer.count=99;
        const auto result=visual[YR_B_KEY](module.user,&key,&answer);
        return result==YR_B_SET && answer.value==YR_B_REPLACE && !answer.count && !answer.selection;
    };
    Verify(!press(0) && press(0x100) && air[21](module.user,&e,nullptr)==YR_B_PASS && tiles==1,
        "U005 modifier exact, toggling off consumes no selection");
    Verify(press(0x100) && air[21](module.user,&e,nullptr)==YR_B_PASS && tiles==2 &&
        word(module.user)==prior,"U005 toggle back, no simulation digest change");
    YR_SidebarConfigV2 denied=local;
    denied.read=[](void*,uint32_t layer,const char* section,const char* name,char* dst,uint32_t n)->int32_t {
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey") && !strcmp(name,"Toggle Digital Display"))
            return std::snprintf(dst,n,"%d",0x14a);
        if (layer==YR_INI_MAP && !strcmp(section,"GlobalControls") && !strcmp(name,"ToggleDigitalDisplayKeyEnabled"))
            return std::snprintf(dst,n,"no");
        return 0;
    };
    hud.input_options(&denied,"Phobos",&input,sizeof(input));
    Verify(!press(0x100) && air[21](module.user,&e,nullptr)==YR_B_PASS && tiles==2 &&
        prior==word(module.user),"U029 map-disabled digital command cannot toggle marker");
    YR_SidebarConfigV2 clash=local;
    clash.read=[](void*,uint32_t layer,const char* section,const char* name,char* dst,uint32_t n)->int32_t {
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey") &&
            (!strcmp(name,"Toggle Digital Display") || !strcmp(name,"DeselectOne")))
            return std::snprintf(dst,n,"%d",0x14a);
        return 0;
    };
    hud.input_options(&clash,"Phobos",&input,sizeof(input));
    Verify(!press(0x100) && air[21](module.user,&e,nullptr)==YR_B_PASS && tiles==2,
        "U005 conflicting bindings leave the disabled setting unchanged");
    hud.input_options(&local,"Phobos",&input,sizeof(input));
    Verify(air[21](module.user,&e,nullptr)==YR_B_PASS && tiles==3,"U005 preferences rebind restores enable");
    e={sizeof(e),YR_B_RING};e.kind=1;
    const auto radial=visual[YR_B_RING];
    Verify(radial && radial(module.user,&e,&r)==YR_B_SET && r.value==1,"F019 default ally");
    e.kind=2;
    Verify(radial(module.user,&e,&r)==YR_B_PASS,"F019 unrelated enemy");
    e.data.scene.observer=1;
    Verify(radial(module.user,&e,&r)==YR_B_SET && r.value==1,"F019 authorized observer");
    YR_SidebarConfigV2 settings=local;
    settings.read=[](void*,uint32_t source,const char* section,const char* key,char* dst,uint32_t n)->int32_t {
        if (source==YR_INI_PLAYER && !strcmp(section,"Phobos") &&
            (!strcmp(key,"HideLightFlashEffects") || !strcmp(key,"HideShakeEffects")))
            return std::snprintf(dst,n,"yes");
        return 0;
    };
    hud.input_options(&settings,"Phobos",&input,sizeof(input));
    e={sizeof(e),YR_B_FLASH};e.kind=YR_B_COMBAT_LIGHT;e.type_index=-1;
    Verify(impactHooks[1](module.user,&e,&r)==YR_B_SET && !r.value,"U018 player flash without warhead");
    e.kind=YR_B_SHAKE;e.data.scene.layer=1;e.data.scene.palette=1;
    Verify(impactHooks[1](module.user,&e,&r)==YR_B_SET && !r.value,"U018 player shake in viewport");
    hud.input_options(&local,"Phobos",&input,sizeof(input));
    Verify(impactHooks[1](module.user,&e,&r)==YR_B_PASS && word(module.user)==prior,"U018 missing switch restores native policy");
    const auto remember=visual[YR_B_REMEMBER_RADAR];
    e={sizeof(e),YR_B_REMEMBER_RADAR};e.original=1;e.position={33,45,0};
    e.type_index=6;
    Verify(remember && remember(module.user,&e,&r)==YR_B_SET && !r.value,"X134 production skips camera recall");
    e.type_index=7;r.value=1;
    Verify(remember(module.user,&e,&r)==YR_B_PASS && r.value==1 && word(module.user)==prior,
        "X134 loss remains recallable, no gameplay writes");
    Verify(receiptLife && receiptContext==module.user && visual[YR_B_SETTLED],"U019 registered notification and invalidation");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,55,"P11ORE");
    YR_LocalNoticeV1 session{sizeof(session),YR_NOTICE_SESSION,YR_NOTICE_READY,0,19};
    receiptLife(receiptContext,&session);
    static int incomeTiles;
    incomeTiles=0;
    canvas.blend=[](const YR_BRasterV1* row)->int32_t {
        if (row && row->width==31 && row->height==9) ++incomeTiles;
        return 1;
    };
    YR_BEventV1 cash{sizeof(cash),YR_B_SETTLED};
    cash.actor={19,155,55,YR_TECHNO_BUILDING};cash.owner={0,0,19};
    cash.kind=YR_B_SETTLED_ORE;cash.type_index=2;cash.original=40;cash.tick=12;
    const auto beforeMoney=word(module.user);
    Verify(visual[YR_B_SETTLED](module.user,&cash,nullptr)==YR_B_PASS && cash.original==40,"U019 observe only");
    cash.kind=YR_B_SETTLED_GRIND;cash.original=60;cash.tick=13;
    visual[YR_B_SETTLED](module.user,&cash,nullptr);
    e={sizeof(e),YR_B_MARKER};e.kind=YR_B_MARKER_AFTER;e.actor=cash.actor;e.owner=cash.owner;
    e.position={100,100,0};e.tick=15;m.flags=YR_B_MARKER_OWN;m.render=&canvas;m.strength=10;
    Verify(air[21](module.user,&e,nullptr)==YR_B_PASS && incomeTiles==1 &&
        word(module.user)==beforeMoney,"U019 real carrier marker +$100, no simulation digest change");
    session.channel=YR_NOTICE_OBJECT;session.event=YR_NOTICE_OWNER_CHANGED;session.subject=cash.actor;
    receiptLife(receiptContext,&session);
    Verify(air[21](module.user,&e,nullptr)==YR_B_PASS && incomeTiles==1,"U019 capture evicts before marker");
    Verify(visual[YR_B_DAMAGED]!=nullptr,"M003 damage callback present");
    YR_SidebarConfigV2 sharedKey=local;
    sharedKey.read=[](void*,uint32_t layer,const char* section,const char* name,char* dst,uint32_t n)->int32_t {
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey") &&
            (!strcmp(name,"Toggle Digital Display") || !strcmp(name,"Display Damage Numbers")))
            return std::snprintf(dst,n,"%d",0x14a);
        if (layer==YR_INI_RULES && !strcmp(section,"GlobalControls") && !strcmp(name,"DamageNumbersEnabled"))
            return std::snprintf(dst,n,"yes");
        return 0;
    };
    hud.input_options(&sharedKey,"Phobos",&input,sizeof(input));
    Verify(!press(0x100) && beforeMoney==word(module.user),"U029 X113 shared key stays unclaimed");
    YR_SidebarConfigV2 damageCfg=local;
    damageCfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* dest,uint32_t n)->int32_t {
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey") && !strcmp(key,"Display Damage Numbers"))
            return std::snprintf(dest,n,"%d",0x14a);
        if (layer==YR_INI_RULES && !strcmp(section,"GlobalControls") && !strcmp(key,"DamageNumbersEnabled"))
            return std::snprintf(dest,n,"yes");
        return 0;
    };
    hud.input_options(&damageCfg,"Phobos",&input,sizeof(input));
    YR_BEventV1 damage{sizeof(damage),YR_B_DAMAGED};
    damage.target=cash.actor;damage.owner={3,9,19};damage.tick=15;
    damage.data.combat.warhead=90;damage.original=1234;
    const auto hp=[&]{return visual[YR_B_DAMAGED](module.user,&damage,nullptr);};
    const auto showDamage=[&]{return air[21](module.user,&e,nullptr);};
    Verify(hp()==YR_B_PASS && showDamage()==YR_B_PASS && incomeTiles==1,"M003 initially disabled");
    Verify(!press(0) && press(0x100),"X113 gated exact damage hotkey");
    damage.data.combat.warhead=94;
    Verify(hp()==YR_B_PASS && showDamage()==YR_B_PASS && incomeTiles==1,"X113 hidden warhead suppressed");
    damage.data.combat.warhead=90;
    Verify(hp()==YR_B_PASS && showDamage()==YR_B_PASS && incomeTiles==2 &&
        damage.original==1234,"M003 attacker differs from victim");
    cash.kind=YR_B_SETTLED_SHIELD;cash.original=2000;cash.type_index=90;cash.tick=15;
    Verify(visual[YR_B_SETTLED](module.user,&cash,nullptr)==YR_B_PASS &&
        showDamage()==YR_B_PASS && incomeTiles==4,"X113 shield plus hull");
    Verify(press(0x100) && press(0x100) && showDamage()==YR_B_PASS && incomeTiles==4 &&
        beforeMoney==word(module.user),"X113 toggling flushes labels with no game write");
    {
        // ObserveDamage and DamageLabels must both accept a repair even
        // when the committed loss was zero. Verify the emitted glyphs.
        const auto saved=canvas.blend;
        static int count,width;
        static bool cyan,blue,plus;
        count=width=0;
        cyan=blue=plus=false;
        canvas.blend=[](const YR_BRasterV1* row)->int32_t {
            ++count;
            width=row->width;
            for (uint32_t i=0;i<row->count;++i) {
                cyan|=row->pixels[i]==0xff16ffffu;
                blue|=row->pixels[i]==0xff00a0ffu;
            }
            plus|=row->height>2 && row->width>3 && row->pixels[row->width*2+3]==0xff00a0ffu;
            return 1;
        };
        auto sendShield=[&](int loss,int display) {
            cash.original=loss;
            cash.data.shield_settled={sizeof(cash.data.shield_settled),display};
            return visual[YR_B_SETTLED](module.user,&cash,nullptr)==YR_B_PASS && showDamage()==YR_B_PASS &&
                cash.original==loss && cash.data.shield_settled.display==display;
        };
        Verify(sendShield(11,0) && !count,"Mix forced break consumes HP without a label");
        cash.type_index=94;
        Verify(sendShield(0,-127) && !count,"Mix hidden shield repair does not draw");
        cash.type_index=90;
        Verify(sendShield(0,-127) && count==1 && width==25 && blue && plus && !cyan,
            "Mix zero-loss shield repair renders a signed blue label");
        Verify(sendShield(4,1298) && count==2 && width==31 && cyan,
            "Mix positive shield overkill shows the full clamped amount in cyan");
        Verify(press(0x100) && press(0x100) && showDamage()==YR_B_PASS && count==2 &&
            beforeMoney==word(module.user),"Mix shield labels flush without simulation writes");
        canvas.blend=saved;
    }
    // Exercise the actual P11 damage path, not just the settings helper.
    {
        static int lines,queries,mode;
        static uint32_t units;
        static uint16_t first;
        lines=queries=mode=0;
        YR_BEventV1 hot{sizeof(hot),YR_B_KEY};
        hot.type_index=sizeof(YR_BInputV1);
        hot.owner={1,2,19};
        hot.data.input.key=74;
        hot.data.input.modifiers=0x100;
        hot.data.input.localized=[](const char* key)->const uint16_t* {
            ++queries;
            static const uint16_t yes[]={0x5f00,0},no[]={0x5173,0};
            if (mode==1) return nullptr;
            if (mode==2) {
                static uint16_t big[129]{};
                std::fill_n(big,126,uint16_t('a'));
                big[126]=0xd83d;big[127]=0xde00;
                return big;
            }
            if (!strcmp(key,"MSG:DisplayDamageOn")) return yes;
            if (!strcmp(key,"MSG:DisplayDamageOff")) return no;
            return nullptr;
        };
        hot.data.input.message=[](const uint16_t* text,uint32_t n,int ticks)->int {
            Verify(text && n && n<=127 && ticks==90,"U024 local line contract");
            ++lines;units=n;first=*text;
            return mode!=2;
        };
        auto toggleDamage=[&]{
            YR_BReplyV1 result{sizeof(result)};
            return visual[YR_B_KEY](module.user,&hot,&result)==YR_B_SET &&
                result.value==YR_B_REPLACE && !result.count && !result.selection;
        };
        Verify(toggleDamage() && lines==1 && first==0x5173 && units==1 &&
            toggleDamage() && lines==2 && first==0x5f00 && units==1,"U024 localized off/on");
        mode=1;
        Verify(toggleDamage() && lines==3 && first=='D' && units==32,"U024 missing CSF");
        mode=2;
        Verify(toggleDamage() && lines==4 && units==126 && queries==4,"U024 denied line keeps toggle and complete code points");
        hot.type_index=sizeof(YR_BInputV1)-1;
        Verify(toggleDamage() && lines==4 && queries==4,"U024 short key tail");
        hot.type_index=sizeof(YR_BInputV1);
        hot.data.input.message=nullptr;
        Verify(toggleDamage() && lines==4 && queries==4 && beforeMoney==word(module.user),
            "U024 missing message sink is passive");
    }
    static int policy;
    damageCfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* dest,uint32_t n)->int32_t {
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey") && !strcmp(key,"Display Damage Numbers"))
            return std::snprintf(dest,n,"%d",0x14a);
        if (layer==YR_INI_RULES && !strcmp(section,"GlobalControls")) {
            if (!strcmp(key,"DebugKeysEnabled")) return std::snprintf(dest,n,"yes");
            if (policy && !strcmp(key,"DamageNumbersEnabled")) return std::snprintf(dest,n,"no");
        }
        if (!strcmp(section,"Phobos") && !strcmp(key,"DisplayDamageNumbers")) {
            if (layer==YR_INI_RULES) return std::snprintf(dest,n,"yes");
            if (layer==YR_INI_PLAYER && policy==2) return std::snprintf(dest,n,"no");
        }
        return 0;
    };
    policy=0;hud.input_options(&damageCfg,"Phobos",&input,sizeof(input));
    Verify(hp()==YR_B_PASS && showDamage()==YR_B_PASS && incomeTiles==5 && press(0x100),
        "M003 debug fallback and enabled rule");
    policy=1;hud.input_options(&damageCfg,"Phobos",&input,sizeof(input));
    Verify(!press(0x100) && hp()==YR_B_PASS && showDamage()==YR_B_PASS && incomeTiles==6,
        "X113 explicit command veto separate from display default");
    policy=2;hud.input_options(&damageCfg,"Phobos",&input,sizeof(input));
    Verify(!press(0x100) && hp()==YR_B_PASS && showDamage()==YR_B_PASS && incomeTiles==6 &&
        beforeMoney==word(module.user),"X113 local INI veto and stale rows hidden");
    hud.input_options(&local,"Phobos",&input,sizeof(input));
    e={sizeof(e),YR_B_UI_OPTION};e.kind=YR_B_UI_SCHEME;
    e.original=e.current=-1;e.type_index=6;e.instance=2;
    Verify(ui(module.user,&e,&r)==YR_B_SET && r.value==5,"M016 existing registry and UI option");
    e.instance=3;r.value=-1;
    Verify(ui(module.user,&e,&r)==YR_B_PASS && r.value==-1,"M016 unknown entry is native");
    e.instance=2;e.type_index=8;
    Verify(ui(module.user,&e,&r)==YR_B_PASS && r.value==-1 && beforeMoney==word(module.user),
        "M016 unmatched registry and no game write");
    static bool messageCollision;
    messageCollision=false;
    YR_SidebarConfigV2 messages=local;
    messages.read=[](void*,uint32_t layer,const char* section,const char* key,char* dest,uint32_t n)->int32_t {
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey") &&
            (!strcmp(key,"Toggle Message Label") || (messageCollision && !strcmp(key,"Toggle Digital Display"))))
            return std::snprintf(dest,n,"%d",0x14a);
        if (layer==YR_INI_PLAYER && !strcmp(section,"Phobos") && !strcmp(key,"MessageDisplayInCenter"))
            return std::snprintf(dest,n,"yes");
        return 0;
    };
    opened=closed=created=linked=0;rejectOpen=false;
    hud.input_options(&messages,"Phobos",&input,sizeof(input));
    YR_BEventV1 paint{sizeof(paint),YR_B_RENDER};
    paint.data.render.width=800;paint.data.render.height=600;paint.tick=100;
    auto display=[&]{return air[30](module.user,&paint,nullptr);};
    e={sizeof(e),YR_B_UI_OPTION};e.kind=YR_B_UI_TEXT;e.tick=100;
    const uint16_t message[]={65,66,67,0};
    e.data.ui_text={message,15,1,0};
    auto sendText=[&]{r.value=0;return ui(module.user,&e,&r);};
    Verify(sendText()==YR_B_PASS && !created && display()==YR_B_PASS,"U016 render context required");
    rejectOpen=true;
    Verify(sendText()==YR_B_PASS && !r.value && !opened && closed==1,"X143 failed tree remains native");
    rejectOpen=false;
    Verify(sendText()==YR_B_SET && r.value==1 && opened==1 && linked==2 &&
        lastMode==YR_UI_PASS,"U016 existing UI option takes only confirmed label");
    messageCollision=true;
    hud.input_options(&messages,"Phobos",&input,sizeof(input));
    Verify(!press(0x100) && lastMode==YR_UI_PASS && word(module.user)==beforeMoney,
        "U037 U029 shared message and digital key stays unclaimed");
    messageCollision=false;
    hud.input_options(&messages,"Phobos",&input,sizeof(input));
    Verify(!press(0) && press(0x100) && lastMode==YR_UI_AREA,"U037 expand with exact hotkey");
    paint.tick=150;
    Verify(display()==YR_B_PASS && opened==2 && closed==2 && press(0x100) && lastMode==YR_UI_PASS,
        "U037 expanded time frozen");
    paint.tick=165;
    Verify(display()==YR_B_PASS && closed==4 && press(0x100),"U037 expired message in local history");
    session.channel=YR_NOTICE_SESSION;session.event=YR_NOTICE_RESTORED;
    receiptLife(receiptContext,&session);
    Verify(closed==4 && !press(0x100) && display()==YR_B_PASS && closed==5 &&
        !press(0x100) && beforeMoney==word(module.user),"U016 no reentry, restore invalidation, digest stable");
    hud.input_options(&local,"Phobos",&input,sizeof(input));
    static int staged;
    staged=0;
    YR_SidebarConfigV2 page{};
    page.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        if (layer==YR_INI_MAP && !strcmp(section,"Basic") && !strcmp(key,"Tip0"))
            return std::snprintf(out,n,"TXT_HINT");
        return 0;
    };
    e={sizeof(e),YR_B_UI_OPTION};e.kind=YR_B_UI_LOADING_NOTE;e.position={640,480,0};
    e.data.page={&page,nullptr,1,0,[](const char* key,int width,int lines)->int32_t {
        if (!strcmp(key,"TXT_HINT") && width==640 && lines==1) ++staged;
        return 1;
    }};
    Verify(ui(module.user,&e,&r)==YR_B_PASS && staged==1,"P11 existing UI callback stages exactly one note");
}
