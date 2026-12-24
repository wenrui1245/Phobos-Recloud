// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedAsset=ops.asset;
    static bool available=true;
    ops.asset=[](uint64_t g,int kind,const char* name,int id)->int32_t {
        if (g!=19) return -1;
        if (name) return available && kind==YR_TYPE_BULLET && !strcmp(name,"<none>") ? 8 : -1;
        if (kind==YR_TYPE_WEAPON && (id==80 || id==81)) return id-80;
        if (kind==YR_TYPE_WARHEAD && (id==90 || id==92)) return id-90;
        return -1;
    };
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_TRIGGER_PLAN;e.kind=YR_B_AFTER_IMPACT;
    e.actor={19,23,24,YR_TECHNO_UNIT};e.owner={1,2,19};e.target={19,32,41,YR_TECHNO_UNIT};
    e.position={501,504,42};e.instance=301;e.type_index=70;
    auto& p=e.data.trigger_plan;p.weapon=80;p.warhead=90;p.damage=765;
    YR_BReplyV1 a{};
    auto ask=[&]{a={sizeof(a)};return hitOrdersHooks[0](module.user,&e,&a);};
    Verify(ask()==YR_B_SET && a.count==3 && a.actions[0].index==1 && a.actions[1].index==2 &&
        a.actions[2].index==1 && a.actions[0].damage==0 && a.actions[1].damage==-6 &&
        a.actions[2].damage==-6 && a.actions[0].action==YR_B_FULL_WARHEAD && a.actions[0].distance==8 &&
        a.actions[1].action==YR_B_SPLASH && a.actions[2].action==YR_B_SPLASH &&
        !a.actions[2].distance && a.actions[2].position.x==501 && a.actions[2].position.z==42 &&
        a.actions[2].source.id==24 && a.actions[2].target.id==41 && a.actions[2].owner.id==2,
        "ordered extra warheads, duplicate, repeat-last damage and full flags");
    p.warhead=92;
    Verify(ask()==YR_B_SET && a.count==5 && a.actions[0].action==YR_B_IMPACT_STRIKE &&
        a.actions[2].action==YR_B_FULL_WARHEAD,"preserve existing super batch before extras");
    available=false;
    Verify(ask()==YR_B_SET && a.count==2,"unresolved dummy retains existing launch commands only");
    available=true;p.warhead=90;p.weapon=-1;
    Verify(ask()==YR_B_PASS && !a.count,"weaponless impact cannot invent extras");
    p.weapon=81;
    Verify(ask()==YR_B_STOP && a.value==YR_B_REQUEST_ROLLS && a.count==1 && !a.actions,
        "one probabilistic warhead requests one native double");
    double draw=.25;
    e.current=YR_B_ROLLS_READY;p.samples=&draw;p.count=1;
    Verify(ask()==YR_B_SET && a.count==1 && a.actions->damage==12 && a.actions->index==1 &&
        a.actions->action==YR_B_SPLASH,"inclusive chance uses weapon damage, not projectile strength");
    draw=.25001;
    Verify(ask()==YR_B_PASS && !a.count,"chance miss");
    draw=-1.;
    Verify(ask()==YR_B_PASS && !a.count,"reject malformed roll");
    e.current=0;e.owner.generation=20;
    Verify(ask()==YR_B_PASS && !a.count,"stale attribution consumes no roll");
    ops.asset=savedAsset;
}
