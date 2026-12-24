// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the public DLL callbacks, including in-flight reconfiguration.
{
    auto a=born;
    a.stage=YR_B_INITIAL;a.position={10,20,10};a.target={};a.data.flight={};
    a.data.flight.destination={83,20,10};a.data.flight.warhead=90;
    YR_BReplyV1 f{};
    auto call=[&](YR_BEventV1& ev) {
        f={sizeof(f)};
        return air[ev.stage==YR_B_INITIAL ? 33 : 34](module.user,&ev,&f);
    };
    a.type_index=87;
    Verify(call(a)==YR_B_STOP && f.vx==50 && !f.vz,"fixed reach launch");
    auto path=a;path.stage=YR_B_PATH;
    path.data.path={a.position,a.data.flight.destination,50,0,0};
    path.position.x=60;
    Verify(call(path)==YR_B_STOP && f.value==YR_B_MANAGED && f.dx==110,"equal reach is a full step");
    path.position.x=110;
    Verify(call(path)==YR_B_STOP && f.value==YR_B_END_SEGMENT && f.dx==110 && !f.vx,"zero remainder does not snap back");
    // The host persists the source, velocity and the accepted position.
    // A through shot has no DLL cursor. Reload must not invent a snap.
    const auto terminal=f;
    Verify(module.save(module.user,blob.data(),module.state_size) &&
        module.validate(module.user,blob.data(),module.state_size),"straight flight snapshot");
    module.clear(module.user);
    Verify(module.restore(module.user,blob.data(),module.state_size,noActors) &&
        call(path)==YR_B_STOP && f.value==terminal.value && f.dx==terminal.dx &&
        f.dy==terminal.dy && f.count==terminal.count && f.vx==terminal.vx &&
        f.vy==terminal.vy && f.vz==terminal.vz,"same through endpoint after reload");
    path.type_index=88;
    Verify(call(path)==YR_B_STOP && f.value==YR_B_END_SEGMENT && f.dx==116 && f.vx==6,"negative reach extends past aim");
    path.type_index=89;
    Verify(call(path)==YR_B_STOP && f.value==YR_B_MANAGED && f.dx==160,"unlimited pass through");
    path.data.path.destination.z=43;
    Verify(call(path)==YR_B_PASS,"do not infer bridge levels");
    a.type_index=91;
    Verify(call(a)==YR_B_STOP && f.vx==1,"slow axial shot");
    a.data.flight.destination={83,93,10};
    Verify(call(a)==YR_B_PASS,"reject quantized stationary shot at launch");
    a.type_index=90;a.data.flight.destination={10,20,10};
    Verify(call(a)==YR_B_STOP && f.value==YR_B_REQUEST_ROLLS && f.count==1,"rising leg requests exactly one angle");
    double angle=.25;
    auto ready=a;ready.current=YR_B_ROLLS_READY;ready.data.rolls={{},1,&angle};
    Verify(call(ready)==YR_B_STOP && f.value==YR_B_MANAGED && f.vz==50 && call(ready)==YR_B_PASS,"rising launch consumes one draw");
    path.type_index=90;path.position={10,20,60};
    path.data.path={a.position,a.data.flight.destination,0,0,50};
    Verify(call(path)==YR_B_STOP && f.value==YR_B_MANAGED && f.count==110 && f.vz==50,"ascent equality");
    path.position.z=110;
    Verify(call(path)==YR_B_STOP && f.value==YR_B_MANAGED && !f.vz && f.count==110,"zero remainder enters turn");
    path.data.path.vz=0;
    module.clear(module.user);
    Verify(call(path)==YR_B_STOP && f.count==85 && f.vz==-25,"resume from saved turn and use FallSpeed");
    path.position.z=85;path.data.path.vz=-25;
    Verify(call(path)==YR_B_STOP && f.count==60 && f.vz==-25,"resume from descending velocity");
    path.position.z=10;
    Verify(call(path)==YR_B_STOP && f.value==YR_B_END_SEGMENT && f.count==10 && f.vz==-1,"clip and snap falling leg");
    path.position.z=109;path.data.path.vz=0;
    Verify(call(path)==YR_B_PASS,"foreign apex cannot switch phases");
}
