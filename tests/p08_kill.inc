// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedActor=ops.actor;
    const auto savedAsset=ops.asset;
    static bool missing,changed;
    missing=changed=false;
    ops.asset=[](uint64_t generation,int kind,const char* name,int id)->int32_t {
        if (generation!=19) return -1;
        if (kind==YR_TYPE_WARHEAD && !name) return id-90;
        if (kind==YR_TYPE_WEAPON && name) return !strcmp(name,"GUN") ? (missing ? -1:0) :
            !strcmp(name,"SHORT") ? 1:!strcmp(name,"P06BLADE") ? 4:-1;
        return -1;
    };
    ops.actor=[](const YR_TechnoRefV1* ref,int slot,YR_BActorV1* out)->int32_t {
        Verify(ref->id==10 && slot==-1 && (out->struct_size==sizeof(YR_BActorStateV1) || out->struct_size==sizeof(YR_BActorV1)),"never resolve dying victim");
        out->owner={1,changed ? 9:2,19};out->position={500,700,12};out->strength=20;
        if (out->struct_size==sizeof(YR_BActorStateV1)) reinterpret_cast<YR_BActorStateV1*>(out)->active=1;
        return 1;
    };
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,41,"SOME");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,42,"ALLBLOCK");
    YR_BEventV1 e{sizeof(e)};e.owner={1,2,19};e.actor={19,34,10,YR_TECHNO_UNIT};
    e.target={19,35,11,YR_TECHNO_UNIT};e.position={810,610,0};e.tick=80;
    const YR_BHouseV1 victim{3,4,19};
    auto credit=[&](int type,int allies=0,bool capture=false) {
        e.stage=YR_B_KILL;
        e.data.kill={};e.data.kill.victim=victim;e.data.kill.victim_type=type;
        e.data.kill.killer_allies=allies;e.data.kill.capture=capture;
        Verify(hitOrdersHooks[1](module.user,&e,nullptr)==YR_B_PASS,"read only death credit");
    };
    YR_BReplyV1 answer{};
    auto fire=[&]() {
        e.stage=YR_B_TRIGGER_PLAN;e.kind=YR_B_AFTER_KILL;e.data.trigger_plan={};
        e.data.trigger_plan.victim_owner=victim;e.data.trigger_plan.warhead=92;
        answer={sizeof(answer)};return hitOrdersHooks[0](module.user,&e,&answer);
    };
    Verify(fire()==YR_B_PASS,"missing death snapshot");
    credit(40);
    ++e.target.registration;credit(41);
    Verify(fire()==YR_B_SET && answer.count==1 && answer.actions[0].index==1 &&
        answer.actions[0].target.id==10,"nested kill and specific suppression");
    --e.target.registration;
    Verify(fire()==YR_B_SET && answer.count==2 && answer.actions[0].index==0 &&
        answer.actions[0].action==YR_B_FULL_WEAPON && answer.actions[0].damage==53 &&
        !answer.actions[0].target.registration && answer.actions[0].position.x==810 &&
        answer.actions[0].source.id==10 && answer.actions[1].damage==12 && answer.actions[1].position.x==500 &&
        fire()==YR_B_PASS,"death point then live source, one consumption only");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,113,"RevengeType");
    e.instance=e.target.id;e.type_index=113;credit(113);
    Verify(fire()==YR_B_SET && answer.count==3 && answer.actions[0].index==0 &&
        answer.actions[1].index==1 && answer.actions[2].index==4 && answer.actions[2].damage==41 &&
        answer.actions[2].owner.id==victim.id && !answer.actions[2].source.registration &&
        answer.actions[2].target.id==10 && fire()==YR_B_PASS,"N145 then N113 three actions consumed once");
    credit(113,1<<victim.slot);
    Verify(fire()==YR_B_SET && answer.count==2 && answer.actions[0].index==1 &&
        answer.actions[1].index==4,"killer and victim relation masks independent");
    e.instance=e.type_index=0;
    credit(42);Verify(fire()==YR_B_PASS,"all suppressed");
    credit(40,8);Verify(fire()==YR_B_SET && answer.count==1 && answer.actions[0].index==1,"ally filter");
    credit(40,0,true);Verify(fire()==YR_B_PASS,"capture never reports a kill weapon");
    credit(40);changed=true;Verify(fire()==YR_B_PASS,"shooter changed side");changed=false;
    credit(40);missing=true;Verify(fire()==YR_B_SET && answer.count==1 && answer.actions[0].index==1,
        "one missing asset keeps the other branch");missing=false;
    e.target.kind=YR_TECHNO_AIRCRAFT;
    credit(40);Verify(fire()==YR_B_SET && answer.count==1 && answer.actions[0].index==0,"target kind masks separate");
    e.actor={};credit(40);
    Verify(fire()==YR_B_SET && answer.count==1 && !answer.actions[0].source.registration &&
        answer.actions[0].owner.id==2,"house only");
    e.owner={-1,-1};credit(40);
    Verify(fire()==YR_B_SET && answer.count==1 && answer.actions[0].owner.slot==-2 &&
        answer.actions[0].owner.generation==19,"unowned kill");
    credit(40);++e.tick;Verify(fire()==YR_B_PASS,"cross frame ignored");
    credit(40);module.clear(module.user);Verify(fire()==YR_B_PASS,"no stale kills on clear");
    ops.asset=savedAsset;ops.actor=savedActor;
}
