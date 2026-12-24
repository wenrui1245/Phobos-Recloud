// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 input{sizeof(input)};
    YR_BReplyV1 output{};
    auto run=[&](uint32_t stage,int expected) {
        input.stage=stage;output={sizeof(output)};
        Verify(visual[stage]!=nullptr,"effect listener");
        const int result=visual[stage](module.user,&input,&output);
        if (expected<0) return result==YR_B_PASS;
        return result==YR_B_SET && output.value==expected;
    };
    input.owner={0,1,19};
    Verify(run(YR_B_BEACON_KEY,1),"campaign beacon");
    input.kind=5;Verify(run(YR_B_BEACON_KEY,1),"skirmish beacon");
    input.original=1;Verify(run(YR_B_BEACON_KEY,-1),"do not replace existing permission");
    input.original=0;input.owner.generation=0;
    Verify(run(YR_B_BEACON_KEY,-1),"no beacon without session owner");
    input.owner.generation=19;
    input.kind=3;Verify(run(YR_B_BEACON_KEY,-1),"retain network permission");
    input.position={0,2,1};Verify(run(YR_B_BEACON_SLOT,1),"oldest slot zero");
    input.position={1,2,0};Verify(run(YR_B_BEACON_SLOT,2),"oldest slot one");
    input.position={1,2,-1};Verify(run(YR_B_BEACON_SLOT,-1),"incomplete order keeps beacons");
    input.position={2,0,1};Verify(run(YR_B_BEACON_SLOT,3),"oldest slot not smallest");
    input.position.y=2;Verify(run(YR_B_BEACON_SLOT,-1),"malformed beacon order");
    input.kind=YR_B_SYSTEM;input.data.scene.type_name="JET";
    Verify(run(YR_B_REAIM,0),"keep particle system direction");
    input.kind=YR_B_PARTICLE;input.data.scene.type_name="Gas";
    Verify(run(YR_B_DRIFT_LIMIT,0),"gas zero movement");
    input.data.scene.type_name="Ice";Verify(run(YR_B_DRIFT_LIMIT,-1),"unconfigured gas");
    input.kind=0;input.data.scene.type_name="A";
    Verify(run(YR_B_ANIM_SYSTEM,5),"attached system resolution");
    input.kind=1;Verify(run(YR_B_ANIM_SYSTEM,-1),"no early extras system");
    input.owner.generation=18;input.kind=0;
    Verify(run(YR_B_ANIM_SYSTEM,-1),"retired system");
    input.data.combat={};input.data.combat.weapon=80;
    input.owner.generation=19;
    Verify(run(YR_B_DISK_RADIUS,521),"per weapon disk radius");
    input.data.combat.weapon=81;Verify(run(YR_B_DISK_RADIUS,-1),"native radius restored");
    input.owner={};input.type_index=80;
    Verify(run(YR_B_BOLT_STYLE,0) && output.dx==31 && output.dy==1 && output.count==2,
        "straight bolt with clamped life, fixed FLH and disabled second strand");
    input.type_index=90;Verify(run(YR_B_BOLT_STYLE,-1),"unknown weapon");
}
