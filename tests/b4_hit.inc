// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto oldActor=ops.actor;
    const auto oldFacts=ops.target_facts;
    ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* a)->int32_t {
        if (a->struct_size<sizeof(YR_BActorStateV1)) return 0;
        auto& state=*reinterpret_cast<YR_BActorStateV1*>(a);
        state.active=1;state.maximum=40;a->strength=20;a->owner={3,4,19};return 1;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* r)->int32_t {
        if (r->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        reinterpret_cast<YR_BTargetDetailsV1*>(r)->verses_nonzero=1;
        r->owner={3,4,19};r->width=3;r->height=1;r->origin={512,256,0};return 1;
    };
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_TRIGGER_PLAN;e.owner={1,2,19};
    e.target={19,45,9,YR_TECHNO_BUILDING};e.actor={19,44,8,YR_TECHNO_UNIT};
    auto& p=e.data.trigger_plan;p.warhead=92;p.victim_owner={3,4,19};
    YR_BReplyV1 a{};
    auto ask=[&](int phase) {e.kind=phase;a={sizeof(a)};return hitOrdersHooks[0](module.user,&e,&a);};
    Verify(ask(YR_B_BEFORE_HIT)==YR_B_SET && a.count==4 && a.actions[0].action==YR_B_ORDER_SELL &&
        a.actions[0].index==1 && a.actions[1].action==YR_B_FORCE_TRACK &&
        a.actions[2].action==YR_B_ORDER_ATTACK && a.actions[3].action==YR_B_IVAN_TIMER,"forced sale precedes taunt, no pack fallback");
    e.actor={};
    Verify(ask(YR_B_BEFORE_HIT)==YR_B_SET && a.count==3 && a.actions[1].action==YR_B_FORCE_TRACK && a.actions[2].action==YR_B_IVAN_TIMER,"no taunt on lost shooter");
    Verify(ask(YR_B_AFTER_IMPACT)==YR_B_SET && a.count==2 && a.actions[0].action==YR_B_IMPACT_STRIKE &&
        !a.actions[0].owner.generation && a.actions[0].index==0 && a.actions[1].index==1 &&
        a.actions[0].distance==YR_B_IGNORE_DESIGNATORS,"ordered effect-only super launches");
    p.victim_owner.id++;
    Verify(ask(YR_B_BEFORE_HIT)==YR_B_PASS,"captured before order");
    ops.actor=oldActor;ops.target_facts=oldFacts;
}
