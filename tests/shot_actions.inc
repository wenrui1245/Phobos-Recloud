// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 fire{sizeof(fire),YR_B_SHOT_DAMAGE};
    fire.actor={19,5,6,YR_TECHNO_INFANTRY};fire.owner={1,20,19};fire.position={70,80,90};
    fire.current=-7;fire.type_index=80;fire.data.shot_damage={"Gun",3,2,1};
    YR_BReplyV1 result{sizeof(result)};
    auto add=[&] {return shotBonus(module.user,&fire,&result);};
    Verify(shotBonus && add()==YR_B_SET && result.value==-3,"X012 truncate before adding");
    fire.current=INT_MAX;
    Verify(add()==YR_B_PASS,"X012 overflow");
    fire.current=7;fire.data.shot_damage.gattling=0;
    Verify(add()==YR_B_PASS,"X012 ordinary firer");
    fire.stage=YR_B_TRIGGER_PLAN;fire.kind=YR_B_AFTER_SHOT;
    auto& p=fire.data.trigger_plan;p={};p.weapon=80;
    auto afterShot=[&] {return hitOrdersHooks[0](module.user,&fire,&result);};
    Verify(hitOrdersHooks[0] && afterShot()==YR_B_SET && result.count==2 &&
        result.actions[0].action==YR_B_RESET_GATTLING && !result.actions[0].target.registration &&
        result.actions[1].action==YR_B_FULL_WEAPON && result.actions[1].damage==-12 &&
        result.actions[1].target.id==6 && result.actions[1].position.x==70,"X012 + N177 committed shot");
    auto prevLink=reader.read_link;
    auto previousActor=ops.actor;
    p.flags=YR_B_FROM_TRANSPORT;
    reader.read_link=nullptr;
    Verify(afterShot()==YR_B_SET && result.count==1,"N177 carrier unavailable preserves reset");
    reader.read_link=[](const YR_TechnoRefV1*,int k,YR_ActorLinkV1* out)->int32_t {
        *out={{19,30,33,YR_TECHNO_UNIT},1};return k==YR_LINK_TRANSPORTER ? YR_TECHNO_OK:0;
    };
    ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* out)->int32_t {
        out->strength=50;out->position.x=141;return 1;
    };
    Verify(afterShot()==YR_B_SET && result.count==2 && result.actions[1].target.id==33 &&
        result.actions[1].position.x==141 && result.actions[1].source.id==6,"N177 rider targets carrier");
    reader.read_link=prevLink;ops.actor=previousActor;
    fire.owner.generation=20;
    Verify(afterShot()==YR_B_PASS,"N177 expired");
    fire.owner.generation=19;p.weapon=81;
    Verify(afterShot()==YR_B_PASS,"N177 FireInTransport=no");
    p.flags=0;
    Verify(afterShot()==YR_B_SET && result.count==1 && result.actions[0].index==4 &&
        result.actions[0].target.id==6 && result.actions[0].action==YR_B_FULL_WEAPON,"N177 same weapon outside vehicle");
    p.weapon=-1;
    Verify(afterShot()==YR_B_PASS,"N177 absent weapon");
}
