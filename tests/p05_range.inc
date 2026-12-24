// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 d{sizeof(d),YR_B_DISTANCE};
    d.actor={19,50,70,YR_TECHNO_UNIT};d.instance=70;d.type_index=80;
    auto& scene=d.data.scene;
    scene.type_name="gun";
    auto distance=[&](int kind,int flags,int base=1024) {
        d.kind=kind;scene.flags=flags;d.current=d.original=base;
        answer.value=-99;
        auto code=p05Range ? p05Range(module.user,&d,&answer) : -1;
        return code==YR_B_SET ? answer.value : code==YR_B_PASS && answer.value==-99 ? -1 : -2;
    };
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,70,"P05Vet");
    Verify(distance(1,0)==-1,"N118 rookie");
    scene.palette=1;
    Verify(distance(1,0)==1536,"N118 veteran global range");
    scene.palette=2;
    Verify(distance(1,0)==1536 && distance(1,0,-512)==-1,"N118 cumulative single modifier and infinite");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,70,"P05Elite");
    scene.palette=1;
    Verify(distance(1,0)==-1,"N118 elite only");
    scene.palette=2;
    Verify(distance(1,0,1025)==512,"N118 shorten and truncate");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,70,"P05Off");
    Verify(distance(1,0)==-1,"N118 converted type");
    Verify(distance(2,0)==-1 && distance(2,7)==1088,"N175 attack-only movement and local override");
    Verify(distance(2,33)==-1 && distance(2,97)==1280,"N175 exclude burst but retain prefire");
    Verify(distance(2,3,32)==0,"N175 clamp negative reach");
    Verify(distance(3,0,0)==-1 && distance(3,0,1)==-1,"N181 explicit false preserves native");
    d.actor.kind=YR_TECHNO_AIRCRAFT;
    Verify(distance(3,0,0)==1,"N181 aircraft always flat");
    d.actor.kind=YR_TECHNO_UNIT;scene.type_name="SHORT";d.type_index=81;
    Verify(distance(3,0,0)==1,"N181 inherit");
    Verify(distance(2,5)==-1 && distance(2,21)==1536,"N175 close-only global");
    Verify(distance(2,33)==1280 && distance(2,97)==1280,"N175 prefire and burst never double count");
    d.target={20,10,5,YR_TECHNO_UNIT};
    Verify(distance(2,33)==-1,"N175 expired generation");
    d.target={};d.stage=YR_B_ORDER_POLICY;d.instance=80;d.current=d.original=32;d.data.order_policy={};
    auto& order=d.data.order_policy;
    order.weapon_name="GUN";order.rearm=7;
    auto keep=[&](int kind) {
        d.kind=kind;answer.value=-77;
        auto code=air[7](module.user,&d,&answer);
        return code==YR_B_SET ? answer.value : code==YR_B_PASS && answer.value==-77 ? -1 : -2;
    };
    Verify(keep(YR_B_POLICY_MIN_RANGE)==640 && keep(YR_B_POLICY_MAX_RANGE)==-1,"N178 positive minimum only");
    order.rearm=6;
    Verify(keep(YR_B_POLICY_MIN_RANGE)==-1,"N178 early stop");
    order.rearm=8;order.human=1;
    Verify(keep(YR_B_POLICY_MIN_RANGE)==-1,"N178 player gate");
    order.human=0;order.weapon_name="SHORT";d.instance=81;
    const auto old=ops.actor;
    static int lockDistance=896;
    ops.actor=[](const YR_TechnoRefV1* ref,int slot,YR_BActorV1* a)->int32_t {
        if(slot!=-1) return 0;
        a->strength=10;
        if(ref->id==70 && a->struct_size==sizeof(YR_BActorStateV1)) {
            auto& live=*reinterpret_cast<YR_BActorStateV1*>(a);
            live.active=1;live.target={19,11,71,YR_TECHNO_UNIT};return 1;
        }
        if(ref->id!=71 || lockDistance<0) return 0;
        a->position.x=lockDistance;return 1;
    };
    Verify(keep(YR_B_POLICY_MAX_RANGE)==896,"N178 negative lock threshold");
    lockDistance=895;
    Verify(keep(YR_B_POLICY_MAX_RANGE)==1024,"N178 inside lock threshold");
    lockDistance=-1;
    Verify(keep(YR_B_POLICY_MAX_RANGE)==-1,"N178 stale lock");
    ops.actor=old;
}
