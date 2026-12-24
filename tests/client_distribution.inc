// SPDX-License-Identifier: GPL-3.0-or-later
{
    int variation=0;
    YR_SidebarConfigV2 choices{"",&variation,[](void* p,uint32_t layer,const char* section,const char* name,
        char* dest,uint32_t cap)->int32_t {
        const int v=*static_cast<int*>(p);
        const char* text=nullptr;
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey")) {
            if (!strcmp(name,"Switch No Move Command")) text="88";
            if (!strcmp(name,"Distribution Mode Hold Down")) text="89";
            if (!strcmp(name,"Distribution Mode Spread")) text="90";
            if (!strcmp(name,"Distribution Mode Filter")) text="91";
            if (v==2 && !strcmp(name,"DeselectOne")) text="88";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"GlobalControls")) {
            if (!strcmp(name,"AllowSwitchNoMoveCommand") && v!=1) text="yes";
            if (!strcmp(name,"AllowDistributionCommand") && v) text="yes";
            if (!strcmp(name,"AllowDistributionCommand.AffectsAllies")) text="no";
        }
        if (layer==YR_INI_PLAYER && !strcmp(section,"Phobos")) {
            if (!strcmp(name,"DefaultApplyNoMoveCommand") && v==1) text="no";
            if (!strcmp(name,"DefaultDistributionSpreadMode") && v==2) text="8";
            if (!strcmp(name,"DefaultDistributionFilterMode") && v==2) text="-1";
        }
        return text ? std::snprintf(dest,cap,"%s",text) : 0;
    },nullptr};
    const auto before=word(module.user);
    YR_BEventV1 q{sizeof(q),YR_B_CLICK};
    q.actor={19,9,300,YR_TECHNO_UNIT};q.target={19,10,301,YR_TECHNO_BUILDING};
    q.owner={1,4,19};q.original=q.current=2;q.kind=5;q.instance=1;q.type_index=2;
    q.data.click.test=[](const YR_TechnoRefV1*)->int32_t {Verify(false,"never probe unseen targets");return 0;};
    auto click=[&] {
        YR_BReplyV1 out{sizeof(out)};
        return visual[YR_B_CLICK](module.user,&q,&out)==YR_B_SET ? out.value : -1;
    };
    Verify(visual[YR_B_CLICK] && click()==-1,"no preferences retain host");
    hud.input_options(&choices,"Phobos",&input,sizeof(input));
    k.key=88;k.count=0;k.selection=nullptr;k.modifiers=0;
    Verify(click()==-1 && pick(YR_B_KEY)==YR_B_REPLACE && !ans.count && click()==2,"default apply, switch to guard");
    q.kind=2;Verify(click()==-1,"no group mismatch");q.kind=5;
    q.instance=2;Verify(click()==-1,"out of selection");q.instance=0;
    q.target.generation=18;Verify(click()==-1,"stale target");q.target.generation=19;
    q.original=5;Verify(click()==-1,"cannot override native attack");q.original=2;
    Verify(pick(YR_B_KEY)==YR_B_REPLACE && click()==-1,"restore normal action");
    variation=1;hud.input_options(&choices,"Phobos",&input,sizeof(input));
    Verify(click()==2 && pick(YR_B_KEY)==-1,"disabled shortcut preserves player default");
    variation=2;hud.input_options(&choices,"Phobos",&input,sizeof(input));
    Verify(pick(YR_B_KEY)==-1 && click()==-1,"ambiguous shortcut ignored");
    k.key=89;Verify(pick(YR_B_KEY)==-1,"no candidate feed, do not consume hold key");
    hud.input_options(nullptr,"Phobos",&input,sizeof(input));
    Verify(click()==-1 && word(module.user)==before,"reset local choices without changing simulation");
    PhobosClient::Distribution d;
    variation=0;d.bind(choices);
    Verify(!d.enabled && !d.press(90),"range keys opt-in");
    variation=1;d.bind(choices);
    Verify(d.filter==2 && d.radius(true,false,false,2)==8 &&
        !d.radius(false,false,false,2) && !d.radius(true,true,false,2) &&
        !d.radius(true,false,true,2) && !d.radius(true,false,false,1),"range gates");
    Verify(!d.scroll(1,false) && d.scroll(1,true) && d.spread==3 && d.press(90) && !d.spread,"spread wrap");
    Verify(d.press(91) && d.filter==3 && !d.match(true,true,false,false,false,false,false) &&
        d.match(false,false,false,true,false,false,false) && !d.match(true,true,true,false,false,true,false),
        "group filter, fake pair and grinder");
    variation=2;d.bind(choices);
    Verify(d.spread==3 && !d.filter && !d.match(true,true,true,false,true,false,true),"clamp modes, omit neutral");
    PhobosClient::Distribution::Quota quota;
    int tested=0;
    auto accepts=[&](unsigned i){++tested;return i!=1;};
    Verify(quota.choose(65,accepts)==-1 && !tested && quota.choose(3,accepts)==0 &&
        quota.choose(3,accepts)==2 && quota.choose(3,accepts)==2 &&
        quota.choose(3,accepts)==0 && quota.used[0]==2 && quota.used[2]==2,
        "bounded click quota, skip invalid and alternate eligible targets");
}
