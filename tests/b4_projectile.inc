// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto ev=born;
    ev.type_index=99;ev.owner={};ev.actor={};
    YR_BReplyV1 answer{};
    auto query=[&](int i,unsigned stage) {
        Verify(projectileHooks[i]!=nullptr,"projectile subscription");
        ev.stage=stage;answer={sizeof(answer)};
        return projectileHooks[i](module.user,&ev,&answer);
    };
    Verify(query(0,YR_B_GRAVITY)==YR_B_SET && answer.value==2816,"floater gravity based on projectile generation");
    ev.data.scene={};ev.current=0;
    Verify(query(6,YR_B_CLUSTER_RANGE)==YR_B_STOP && answer.value==((512<<16)|64),"cluster before random");
    Verify(query(7,YR_B_BEAM)==YR_B_SET && answer.value==-70,"shape image depth");
    Verify(query(9,YR_B_PROJECTILE_PALETTE)==YR_B_SET && answer.value==1,"voxel animation palette");
    ev.data.scene.layer=-1;
    Verify(query(8,YR_B_SHRAPNEL)==YR_B_SET && !(answer.value&1),"empty ground explicitly denied");
    ev.current=1;
    Verify(query(8,YR_B_SHRAPNEL)==YR_B_SET && (answer.value&1),"native shrapnel grant preserved");
    ev.current=0;
    ev.data.scene.layer=5;
    Verify(query(8,YR_B_SHRAPNEL)==YR_B_SET && answer.value==(YR_B_SHRAPNEL_EMIT|YR_B_SHRAPNEL_WEAPON),
        "building permits weapon-filtered fragments");
    ev.type_index=100;
    Verify(query(6,YR_B_CLUSTER_RANGE)==YR_B_STOP && answer.value==((256<<16)|256),"equal range");
    ev.data.scene.layer=-1;ev.data.scene.palette=-1;
    Verify(query(8,YR_B_SHRAPNEL)==YR_B_SET && answer.value==1,"ground permits fragments");
    Verify(query(10,YR_B_VOXEL_PALETTE)==YR_B_PASS,"absent firer palette");
    ev.data.scene.palette=7;
    Verify(query(10,YR_B_VOXEL_PALETTE)==YR_B_SET && answer.value==7,"fire-time scheme");
    ev.type_index=101;
    Verify(query(6,YR_B_CLUSTER_RANGE)==YR_B_PASS,"inverted bounds");
    ev.type_index=99;
    ev.instance=302;
    Verify(query(0,YR_B_GRAVITY)==YR_B_PASS,"no generation after retirement");
    ev.instance=301;ev.type_index=100;
    Verify(query(1,YR_B_RESOURCE)==YR_B_SET && answer.value==777,"altitude without an owner");
    ev.kind=0;
    Verify(query(1,YR_B_RESOURCE)==YR_B_PASS,"protect unrelated resources");
    ev.owner=born.owner;
    Verify(query(2,YR_B_HOME)==YR_B_SET && answer.value==1,"reuse last aim");
    ev.kind=1;
    Verify(query(2,YR_B_HOME)==YR_B_SET && answer.value==1,"remember live aim");
    ev.type_index=99;ev.position={10,10,10};ev.data.flight={};
    ev.data.flight.weapon=81;ev.data.flight.destination={110,10,10};
    Verify(query(4,YR_B_PITCH)==YR_B_STOP && answer.value==YR_B_VELOCITY &&
        std::abs(answer.vx-.45*std::sqrt(330.))<1.e-9 && std::abs(answer.vz*answer.vx-137.5)<1.e-9,
        "pitch uses actual weapon lobber and floater gravity");
    ev.data.flight.weapon=888;
    Verify(query(4,YR_B_PITCH)==YR_B_PASS,"no inferred weapon");
    ev.kind=0;ev.data.dispersion={300.75f,100,500,80,320};
    Verify(query(3,YR_B_DISPERSION)==YR_B_STOP && answer.value==1 && answer.count==25 &&
        answer.dx==160 && answer.dy==480,"interpolate near to far at truncated distance");
    ev.data.dispersion.distance=999;
    Verify(query(3,YR_B_DISPERSION)==YR_B_STOP && answer.dx==64 && answer.dy==640,"clamp far");
    ev.data.dispersion.minimum=500;
    Verify(query(3,YR_B_DISPERSION)==YR_B_STOP && answer.dx==160 && answer.dy==480,"coincident bounds use half");
    ev.type_index=101;ev.kind=1;
    Verify(query(3,YR_B_DISPERSION)==YR_B_STOP && answer.value==2 && answer.count==0 &&
        answer.dx==256 && answer.dy==640,"zero chance retains inclusive zero and doubles invisible bounds");
    ev.data.dispersion.range=0;
    Verify(query(3,YR_B_DISPERSION)==YR_B_PASS,"zero divisor returns native policy");
    ev.data.combat.warhead=90;
    Verify(query(5,YR_B_INSTANT)==YR_B_SET && answer.value==1,"eligible invisible round");
    ev.data.combat.warhead=-1;
    Verify(query(5,YR_B_INSTANT)==YR_B_PASS,"missing warhead");
}
