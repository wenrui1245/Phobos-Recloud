// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 ev{sizeof(ev)};YR_BReplyV1 ans{};
    ev.owner={1,2,19};ev.kind=YR_B_UI_CHAT;ev.stage=YR_B_UI_OPTION;
    Verify(ui(module.user,&ev,&ans)==YR_B_PASS,"short reply");
    ans.struct_size=sizeof(ans);
    Verify(ui(module.user,&ev,&ans)==YR_B_SET && ans.value==1,"allow solo chat");
    auto pick=[&](uint32_t stage) {
        ev.stage=stage;ans={sizeof(ans)};
        Verify(visual[stage]!=nullptr,"local input callback");
        return visual[stage](module.user,&ev,&ans)==YR_B_SET ? ans.value : -1;
    };
    ev.kind=0;
    Verify(pick(YR_B_POINTER)==0,"ignore overlay");
    ev.kind=6;ev.actor={19,2,14,YR_TECHNO_UNIT};ev.type_index=19;
    ev.data.audience.relation=2;
    Verify(pick(YR_B_POINTER)==0,"ignore ally");
    ev.data.audience.relation=3;
    Verify(pick(YR_B_POINTER)==-1,"retain enemy pointer");
    ev.kind=2;
    Verify(pick(YR_B_DEFAULT_VISUAL)==4,"enemy visual");
    ev.kind=0;
    Verify(pick(YR_B_DEFAULT_VISUAL)==1,"self visual");
    static YR_BSelectionV1 list[3]{
        {{19,11,10,YR_TECHNO_UNIT},19},{{19,12,11,YR_TECHNO_UNIT},19},{{19,13,12,YR_TECHNO_UNIT},19}};
    auto& k=ev.data.input;k={};
    k.selection=list;k.count=3;k.key=71;
    Verify(pick(YR_B_KEY)==YR_B_REMOVE_SELECTION && ans.count==3 &&
        ans.selection[0].id==12 && ans.selection[2].id==10,"remove first five in reverse order");
    k.key=70;Verify(pick(YR_B_KEY)==YR_B_REMOVE_SELECTION && ans.count==1 &&
        ans.selection[0].id==10,"remove first");
    k.key=72;Verify(pick(YR_B_KEY)==-1,"no old input tail");
    ev.type_index=sizeof(k);
    k.next_owned=[](uint64_t* cur,YR_BSelectionV1* item)->int32_t {
        if (*cur>=3) return 0;
        *item=list[(*cur)++];return 1;
    };
    k.traits=[](const YR_TechnoRefV1* p)->int32_t {
        return YR_B_DEFAULT_HARVESTER|YR_B_CONTROLLED|(p->id==11 ? 0 : YR_B_ON_SCREEN)|
            (p->id==10 ? YR_B_PERMANENT : 0);
    };
    k.harvesting=[](const YR_TechnoRefV1* p)->int32_t {return p->id==11;};
    Verify(pick(YR_B_KEY)==YR_B_FOCUS_SELECTION && ans.selection[0].id==12,"skip working miner");
    k.count=1;k.selection=list+2;
    Verify(pick(YR_B_KEY)==YR_B_FOCUS_SELECTION && ans.selection[0].id==10,"wrap to first miner");
    k.harvesting=[](const YR_TechnoRefV1*)->int32_t {return 1;};
    Verify(pick(YR_B_KEY)==YR_B_SELECTION_MISS && !ans.count,"no idle miner");
    k.key=73;Verify(pick(YR_B_KEY)==YR_B_SELECT_GROUP && ans.count==1 && ans.selection[0].id==12,
        "exclude permanent and off-screen captures");
    k.modifiers=256;Verify(pick(YR_B_KEY)==-1,"wrong modifiers");
    k.modifiers=0;k.key=72;
    YR_BSelectionV1 stale=list[0];stale.object.generation=18;k.selection=&stale;
    Verify(pick(YR_B_KEY)==-1,"retired idle pivot cannot select a new actor");
    k.key=70;Verify(pick(YR_B_KEY)==-1,"retired deselection");
    k.selection=nullptr;k.count=0;
    Verify(pick(YR_B_KEY)==-1,"empty deselection");
    k.key=72;Verify(pick(YR_B_KEY)==YR_B_SELECTION_MISS,"empty selection, no idle workers");
    k.next_owned=[](uint64_t*,YR_BSelectionV1*)->int32_t {return 0;};
    k.key=73;Verify(pick(YR_B_KEY)==YR_B_SELECTION_MISS,"no captured candidates");
    static int printed=0,lookups=0;
    printed=lookups=0;
    k.localized=[](const char* id)->const uint16_t* {
        static const uint16_t miner[]={'M',0},generic[]={'G',0};
        ++lookups;
        if (!strcmp(id,"MSG:NothingSelectedOreMiner")) return miner;
        if (!strcmp(id,"MSG:NothingSelectedCaptured")) return nullptr;
        return !strcmp(id,"MSG:NothingSelected") ? generic : nullptr;
    };
    k.message=[](const uint16_t* msg,uint32_t length,int32_t ticks)->int32_t {
        if (length==1 && ticks>0) printed=*msg;
        return 1;
    };
    k.key=72;
    Verify(pick(YR_B_KEY)==YR_B_SELECTION_MISS && printed=='M' && lookups==1,"dedicated idle miner message");
    k.key=73;
    Verify(pick(YR_B_KEY)==YR_B_SELECTION_MISS && printed=='G' && lookups==3,"captured message falls back to generic");
    k.message=nullptr;printed=0;
    Verify(pick(YR_B_KEY)==YR_B_SELECTION_MISS && !printed && lookups==3,"native error cue without message service");
    k.localized=nullptr;
    k.selection=list;k.count=3;
    int mode=0;
    YR_SidebarConfigV2 gates{"",&mode,[](void* ctx,uint32_t layer,const char* section,const char* key,
            char* dest,uint32_t cap)->int32_t {
        const int variant=*static_cast<int*>(ctx);
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey")) {
            const int code=!strcmp(key,"DeselectOne") ? 70 : !strcmp(key,"DeselectFive") ? 71 :
                !strcmp(key,"Next Idle Harvester") ? (variant==2 ? 70 : 72) :
                !strcmp(key,"Select Captured Units") ? 73 : 0;
            const int n=std::snprintf(dest,cap,"%d",code);
            return variant==3 ? -1 : n;
        }
        if (strcmp(section,"GlobalControls") || (strcmp(key,"DeselectObjectKeysEnabled") &&
            strcmp(key,"NextIdleHarvesterKeyEnabled"))) return 0;
        if (layer==YR_INI_RULES) return std::snprintf(dest,cap,"no");
        if (layer==YR_INI_MAP) return std::snprintf(dest,cap,"%s",variant ? "yes" : "bad");
        return 0;
    },nullptr};
    Verify(hud.input_options(&gates,"Phobos",&input,sizeof(input))>=0,"refresh local command gates");
    Verify(pick(YR_B_KEY)==-1,"select captured defaults off after rebind");
    k.key=72;Verify(pick(YR_B_KEY)==-1,"bad map flag keeps rule disabled");
    k.key=71;Verify(pick(YR_B_KEY)==-1,"disabled deselect five");
    k.key=70;Verify(pick(YR_B_KEY)==-1,"disabled deselect one");
    mode=1;hud.input_options(&gates,"Phobos",&input,sizeof(input));
    Verify(pick(YR_B_KEY)==YR_B_REMOVE_SELECTION && ans.count==1,"map enables deselect");
    k.key=72;Verify(pick(YR_B_KEY)==YR_B_SELECTION_MISS,"map enables miner key");
    mode=2;hud.input_options(&gates,"Phobos",&input,sizeof(input));
    k.key=70;Verify(pick(YR_B_KEY)==-1,"ambiguous binding passes");
    mode=3;hud.input_options(&gates,"Phobos",&input,sizeof(input));
    Verify(pick(YR_B_KEY)==-1,"failed read rejects stale key bytes");
    hud.input_options(&local,"Phobos",&input,sizeof(input));
    Verify(pick(YR_B_KEY)==YR_B_REMOVE_SELECTION,"restore default commands");
    hud.input_options(nullptr,"Phobos",&input,sizeof(input));
    Verify(pick(YR_B_KEY)==-1,"reset clears local commands");
    #include "client_switches.inc"
    #include "client_distribution.inc"
    hud.input_options(&local,"Phobos",&input,sizeof(input));
}
