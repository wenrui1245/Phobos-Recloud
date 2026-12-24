// SPDX-License-Identifier: GPL-3.0-or-later
{
    int mode=0;
    YR_SidebarConfigV2 cfg{"",&mode,[](void* ctx,uint32_t layer,const char* id,const char* key,
                                      char* dst,uint32_t cap)->int32_t {
        const int m=*static_cast<int*>(ctx);
        const char* v="";
        if (!strcmp(id,"CombatDamage")) {
            if (!strcmp(key,"AutoDeath.AllowLimboed")) v="no";
            if (!strcmp(key,"AutoDeath.OnOwnerChange.IgnoreRevertOnExit")) v="yes";
        } else if (layer==YR_INI_RULES) {
            if (!strcmp(key,"AutoDeath.Behavior")) v=(m==1 || m==7) ? "Vanish" : m==2 ? "Sell" : "Kill";
            if (!strcmp(key,"AutoDeath.AfterDelay") && m!=6) v="15";
            if (!strcmp(key,"AutoDeath.OnOwnerChange")) v="yes";
            if (!strcmp(key,"AutoDeath.OnAmmoDepletion")) v="yes";
            if (m==3 && !strcmp(key,"AutoDeath.TechnosExist")) v="T,AA";
            if ((m==4 || m==11 || m==12) && !strcmp(key,"AutoDeath.PlayerMoney.Min")) v="10";
            if (m==11 && !strcmp(key,"AutoDeath.TechnosExist")) v="A,B";
            if (m==11 && !strcmp(key,"AutoDeath.PlayerPowerState")) v="Low";
            if (m==10 && !strcmp(key,"AutoDeath.PlayerMoney.Max")) v="-1";
            if (m==13 && !strcmp(key,"AutoDeath.PlayerMoney.Max")) v="0";
            if (m==14 && !strcmp(key,"AutoDeath.PlayerPowerState")) v="Full";
            if (m==15 && !strcmp(key,"AutoDeath.TechnosDontExist")) v="None,BASE";
            if (m==16 && !strcmp(key,"AutoDeath.TechnosExist")) return int32_t(cap)-1;
            if (!strcmp(key,"AutoDeath.VanishAnimation")) {
                if (m==5) v="A,B";
                if (m==7) v="  VANISH1  ";
                if (m==8) v="VANISH1 VANISH2";
                if (m==9) v="0123456789012345678901234567890123456789012345678901234567890123";
            }
        } else if (layer==YR_INI_MAP) {
            if (m==1 && !strcmp(key,"AutoDeath.AllowLimboed")) v="yes";
            if (m==11 && !strcmp(key,"AutoDeath.PlayerMoney.Min")) v="-1";
            if (m==11 && !strcmp(key,"AutoDeath.PlayerPowerState")) v="None";
            if (m==11 && !strcmp(key,"AutoDeath.TechnosExist")) v="<none>";
            if (m==11 && !strcmp(key,"AutoDeath.VanishAnimation")) v="none";
            if (m==12 && !strcmp(key,"AutoDeath.PlayerMoney.Min")) v="invalid";
            if (m==1 && !strcmp(key,"AutoDeath.OnOwnerChange.ComputerToHuman")) v="no";
        }
        return std::snprintf(dst,cap,"%s",v);
    },nullptr};
    YR_UnitBindV1 req{sizeof(req),YR_PLAN_DEATH,&cfg,"TEST",0};
    YR_DeathPlanV1 plan{sizeof(plan)};
    YR_UnitFactsV1 q{sizeof(q),YR_DECIDE_DEATH,"test",22,100};
    YR_UnitChoiceV1 answer{sizeof(answer),-1};
    auto& d=q.data.death;
    auto load=[&](int m){mode=m;return api->bind(&req,&plan,sizeof(plan));};
    auto choose=[&](int value){answer.value=-1;return api->decide(&q,&answer)==1 && answer.value==value;};
    Verify(!api->bind(&req,&plan,sizeof(plan)-1) && !api->decide(&q,&answer),"death short bind");
    Verify(load(0) && plan.enabled && !plan.limbo && !plan.money && !plan.power,"death type bind");
    d.elapsed=14;Verify(choose(0),"no magazine, before expiry");
    d.elapsed=15;Verify(choose(1) && choose(1),"expiry, no private mutation");
    d.elapsed=0;d.capacity=4;Verify(choose(1),"ammo exhausted");
    d.ammo=1;d.pending=1;d.hidden=1;Verify(choose(0),"hidden waits");
    d.hidden=0;Verify(choose(1),"pending removal");
    q.operation=YR_DECIDE_OWNER;d.pending=0;
    Verify(choose(1),"both owner directions include same control class");
    d.passenger=1;Verify(choose(0),"limbo disabled");
    d.restoring=1;Verify(choose(0),"ignore revert on exit");
    d.pending=1;
    Verify(!api->decide(&q,&answer),"no fabricated timer on exit");
    Verify(load(6) && choose(2),"cancel pending exit without delay");
    d.restoring=0;Verify(choose(2),"cancel pending passenger");
    d.pending=0;Verify(choose(0),"nothing to cancel");
    d={};d.human=1;
    Verify(load(1) && plan.limbo && choose(1),"human to computer");
    d.human=0;d.next_human=1;Verify(choose(0),"direction override");
    q.operation=YR_DECIDE_DEATH;d.hidden=1;d.pending=1;
    Verify(choose(2) && load(2) && choose(0),"rebind hidden policy");
    d.hidden=0;Verify(choose(3),"sell");
    d.pending=2;Verify(!api->decide(&q,&answer) && answer.value==3,"invalid bit, preserve output");
    d.pending=1;
    Verify(!load(3) && !api->decide(&q,&answer) && !load(4) && !load(5),"defer whole rule, forget old policy");
    Verify(load(7) && !strcmp(plan.vanish_animation,"VANISH1") && choose(2),"single animation and vanish decision");
    Verify(!load(8) && !api->decide(&q,&answer) && !load(9),"ambiguous or truncated animation");
    d={};d.elapsed=14;
    Verify(load(10) && !plan.money && !plan.power && choose(0),"N097 explicit disabled budget keeps independent timer");
    d.elapsed=15;
    Verify(choose(1) && load(11) && !plan.money && !plan.power && !*plan.vanish_animation && choose(1),
        "N097 map clears money, power, type and art without losing independent expiry");
    Verify(!load(12) && !api->decide(&q,&answer) && !load(13) && !load(14) && !load(15) && !load(16),
        "N097 invalid override, real zero cap, power, mixed list or truncated rule must defer");
    d={};d.pending=1;
    Verify(load(1) && !*plan.vanish_animation && choose(2),"fresh bind");
    req.config=nullptr;req.type=nullptr;
    Verify(api->bind(&req,nullptr,0) && !api->decide(&q,&answer),"death scenario reset");
}
