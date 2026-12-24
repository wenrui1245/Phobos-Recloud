// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,113,"RevengeType");
    auto oldActor=ops.actor;
    ops.actor=[](const YR_TechnoRefV1* ref,int slot,YR_BActorV1* a)->int32_t {
        if (ref->id!=12 || slot!=-1) return 0;
        a->owner={3,13,19};a->strength=60;a->position={500,700,10};return 1;
    };
    YR_BEventV1 kill{sizeof(kill),YR_B_KILL};
    kill.actor={19,62,12,YR_TECHNO_INFANTRY};kill.owner={3,13,19};kill.tick=345;
    kill.target={19,64,18,YR_TECHNO_UNIT};kill.instance=18;kill.type_index=113;
    auto& k=kill.data.kill;
    k.victim={4,14,19};k.victim_type=113;
    YR_BReplyV1 result{sizeof(result)};
    auto notify=[&]() {
        Verify(hitOrdersHooks[1] && hitOrdersHooks[1](module.user,&kill,&result)==YR_B_PASS,"N113 observer only");
    };
    auto settle=[&](int wh) {
        auto event=kill;event.stage=YR_B_TRIGGER_PLAN;event.kind=YR_B_AFTER_KILL;
        event.data.trigger_plan={};
        event.data.trigger_plan.warhead=wh;event.data.trigger_plan.victim_owner=k.victim;
        return hitOrdersHooks[0](module.user,&event,&result);
    };
    Verify(settle(90)==YR_B_PASS,"N113 no destruction notice");
    notify();
    Verify(settle(90)==YR_B_SET && result.count==1 && result.actions->action==YR_B_FULL_WEAPON &&
        result.actions->target.id==12 && !result.actions->source.registration && result.actions->owner.id==14 &&
        result.actions->position.x==500 && result.actions->damage==41 && settle(90)==YR_B_PASS,"N113 one retaliation at killer");
    notify();Verify(settle(91)==YR_B_PASS,"N113 scoped suppression");
    notify();Verify(settle(93)==YR_B_PASS,"N113 blanket suppression");
    k.capture=1;notify();Verify(settle(90)==YR_B_PASS,"N113 capture excluded");
    k.capture=0;k.victim_allies=8;notify();Verify(settle(90)==YR_B_PASS,"N113 diplomacy");
    k.victim_allies=0;notify();++kill.tick;
    Verify(settle(90)==YR_B_PASS,"N113 stale event");
    notify();++kill.actor.registration;
    Verify(settle(90)==YR_B_PASS,"N113 recycled source");
    notify();kill.instance=kill.target.id=19;notify();
    Verify(settle(90)==YR_B_SET,"N113 nested kill");
    kill.instance=kill.target.id=18;
    Verify(settle(90)==YR_B_SET,"N113 outer kill retained");
    notify();onRetire(module.user,18);
    Verify(settle(90)==YR_B_PASS,"N113 retirement");
    notify();module.clear(module.user);
    Verify(settle(90)==YR_B_PASS,"N113 scenario reset");
    ops.actor=oldActor;
}
