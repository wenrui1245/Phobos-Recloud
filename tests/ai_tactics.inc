// SPDX-License-Identifier: GPL-3.0-or-later
{
    using Attack=PhobosAI::Assault;
    using Support=PhobosAI::Support;
    using Action=Support::Action;
    using Role=PhobosAI::MapRole;
    Attack a;Support s;Role r;
    Check(a.wave(150,0,20,-1,true)==-1 && r.weight(7,3,true,true,true)==7);
    YR_SidebarConfigV2 source{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        const char* v="";
        if (layer==YR_INI_RULES && !strcmp(section,"AI")) {
            if (!strcmp(key,"AI.Strategy.AssaultPeriod")) v="1";
            if (!strcmp(key,"AI.System.Support") || !strcmp(key,"AI.System.CombatDeploy") ||
                !strcmp(key,"AI.MapAdaptation")) v="yes";
            if (!strcmp(key,"AI.MapAdaptation.AntiAirWeight")) v="3.5";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"Wave") && !strcmp(key,"AI.MapRole")) v="Naval";
        if (layer==YR_INI_MAP && !strcmp(section,"Wave") && !strcmp(key,"AI.MapRole"))
            v=" AntiAir, NAVAL, AntiAir ";
        return std::snprintf(buf,n,"%s",v);
    }};
    const PhobosRules::Rules ai{source,"AI"};
    a.bind(ai);s.bind(ai);r.bind(ai);
    Check(a.period==600 && a.wave(149,0,20,-1,true)==-1 && a.wave(150,0,20,-1,true)==0);
    Check(a.wave(240,0,20,-1,true)==0 && a.wave(241,0,20,-1,true)==-1 &&
        a.wave(150,0,20,0,true)==-1 && a.wave(150,0,20,-1,false)==-1);
    Attack::Member m{true,true,true,true,true};
    Check(Attack::eligible(m));m.aircraft=true;m.capacity=3;
    Check(!Attack::eligible(m));m.ammo=1;Check(Attack::eligible(m));
    m.groupEligible=false;Check(!Attack::eligible(m));m.groupEligible=true;m.loaded=true;Check(!Attack::eligible(m));
    Support::Incident i{{0,0},{12*256,0},200,20,true,true,true,true,true,false,false,true};
    Check(s.offer(i,3,true,false) && !s.offer(i,4,true,false));
    ++i.frame;Check(!s.threat(i));--i.frame;
    i.attacker.x++;Check(!s.offer(i,0,true,false) && s.offer(i,0,true,true));
    i.victimAlive=false;Check(!s.threat(i));
    i.sea=true;i.discoveredSea=true;i.attacker.x=64*256;
    Check(s.offer(i,0,true,false));i.visible=false;Check(!s.threat(i));
    Support::Order order{{0,0},{0,0},{0,0},{3072,0},599,0,true,true,true,false,false,false};
    Check(s.review(order,true)==Action::Continue);
    ++order.target.x;Check(s.review(order,true)==Action::Return);
    order.air=true;Check(s.review(order,true)==Action::AirControl);
    order.inRange=true;Check(s.review(order,true)==Action::Continue);
    order.now=600;Check(s.review(order,true)==Action::Restore);
    order.unit.x=4000;order.air=false;Check(s.review(order,true)==Action::Return);
    order.sameTask=false;Check(s.review(order,true)==Action::Release);
    Check(Support::returnDone(600,0,{999,0},{0,0},false) &&
        !Support::returnDone(599,0,{768,0},{0,0},false) && Support::returnDone(599,0,{768,0},{0,0},true));
    Support::Deploy d{true,true,true,true,true,true,true,true,false,100,32.};
    Check(s.canDeploy(d));d.complete=false;Check(!s.canDeploy(d));
    d.complete=true;d.friendly=true;Check(!s.canDeploy(d));
    const auto roles=Role::read({source,"Wave"});
    Check(roles==3 && r.weight(7,roles,true,true,true)==24 && r.weight(INT_MAX,3,true,true,true)==INT_MAX);
    Check(r.weight(7,3,true,false,true)==7 && r.weight(7,3,true,true,false)==7 &&
        r.weight(5000,3,true,true,true)==5000 && r.weight(0,3,true,true,true)==0);
}
