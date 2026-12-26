// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto readActor=ops.actor;
    static int parity=0;
    ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* a)->int32_t {
        if (a->struct_size<sizeof(YR_BLauncherV1)) return 0;
        reinterpret_cast<YR_BLauncherV1*>(a)->burst=parity;return 1;
    };
    v=born;v.tick=100;v.type_index=92;v.target={};v.position={10,10,0};
    v.data.flight={};v.data.flight.warhead=90;v.data.flight.destination={110,10,0};
    Verify(call(33,YR_B_INITIAL)==YR_B_STOP && r.dx==60 && r.dy==4 && r.vx==128 && r.count==8,
        "Engrave relative source and speed cap");
    parity=1;
    Verify(call(33,YR_B_INITIAL)==YR_B_STOP && r.dy==16 && r.vx==128,"Engrave odd burst mirrors both offsets");
    v.position={60,16,8};v.data.flight.vx=r.vx;
    call(28,YR_B_CREATE);
    Verify(word(module.user)!=0,"bind offset origin once");
    v.tick=101;
    Verify(call(35,YR_B_FLIGHT)==YR_B_STOP && r.value==YR_B_EXPLODE,"offset length determines duration");
    call(29,YR_B_RETIRE);
    v.position={10,10,0};v.data.flight.vx=0;v.data.flight.weapon=-1;v.type_index=94;
    Verify(call(33,YR_B_INITIAL)==YR_B_PASS,"reject malformed vector");
    v.type_index=95;
    parity=0;
    Verify(call(33,YR_B_INITIAL)==YR_B_STOP && r.value==YR_B_MANAGED_ORIGIN &&
        r.dx==20 && r.dy==6 && r.count==5,"Tracing connection point for even burst");
    parity=1;
    Verify(call(33,YR_B_INITIAL)==YR_B_STOP && r.value==YR_B_MANAGED_ORIGIN &&
        r.dx==20 && r.dy==14 && r.count==5,"Tracing connection point for odd burst");
    v.position={20,14,5};
    call(28,YR_B_CREATE);
    Verify(word(module.user)!=0,"Tracing connection committed");
    call(29,YR_B_RETIRE);
    v.position={10,10,0};
    v.type_index=93;v.data.flight.destination={410,10,0};
    Verify(call(33,YR_B_INITIAL)==YR_B_STOP && r.dx==20 && r.dy==14 && r.count==5,"Tracing mirrored birth");
    v.position={20,14,5};
    call(28,YR_B_CREATE);
    v.data.path={{10,10,0},{410,10,0}};
    Verify(call(34,YR_B_PATH)==YR_B_STOP && r.dx==175 && r.dy==12 && r.count==3,
        "Global attachment follows chase clamp");
    v.data.flight={};v.data.flight.warhead=90;
    auto firer=v.actor;v.actor={};
    Verify(call(35,YR_B_FLIGHT)==YR_B_STOP && r.value==YR_B_EXPLODE,"orphaned primary virtual shot");
    v.actor=firer;v.tick=220;
    Verify(call(35,YR_B_FLIGHT)==YR_B_PASS,"weaponless tracing still live at 119");
    ++v.tick;
    Verify(call(35,YR_B_FLIGHT)==YR_B_STOP && r.value==YR_B_EXPLODE,"weaponless tracing expires at 120");
    call(29,YR_B_RETIRE);
    ops.actor=readActor;
}
