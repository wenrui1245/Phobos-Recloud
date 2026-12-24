// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,105,"P06RIG");
    YR_BEventV1 m{sizeof(m)};
    YR_BReplyV1 r{};
    m.actor={19,404,105,YR_TECHNO_UNIT};m.type_index=105;
    auto& d=m.data.scene;
    const auto send=[&](bool draw,int kind) {
        m.stage=draw ? YR_B_MOUNT_DRAW:YR_B_ROTATION;
        m.kind=kind;r={sizeof(r)};
        const auto fn=clocks[draw ? 7:6];
        return fn ? fn(module.user,&m,&r):-100;
    };
    Verify(send(true,10)==YR_B_SET && r.value==515 && send(false,10)==YR_B_SET && r.value==515,"N130 layout consistency");
    Verify(send(true,1)==YR_B_SET && r.value,"N130 over turret");
    d.frame=3;
    Verify(send(false,11)==YR_B_SET && r.value==257,"N130 second turret second barrel");
    d.layer=1;d.observer=1;
    Verify(send(true,12)==YR_B_SET && r.value==3 && send(false,13)==YR_B_SET && r.value==-8 &&
        send(false,14)==YR_B_SET && r.value==8,"N130 subtract main pivot once");
    Verify(send(false,15)==YR_B_SET && r.value==-5 && send(true,15)==YR_B_SET && r.value==-5,"N130 lateral");
    d.frame=6;
    Verify(send(false,11)==YR_B_SET && !r.value,"N130 wrap");
    d.layer=3;
    Verify(send(false,12)==YR_B_PASS && send(true,15)==YR_B_PASS,"N130 bounds");
    d.flags=2;
    Verify(send(false,2)==YR_B_SET && !r.value,"N131 immobile");
    d.flags=3;
    Verify(send(false,2)==YR_B_PASS,"N131 target present");
    d.facing=61440;d.brightness=12288;m.original=d.facing;
    Verify(send(false,19)==YR_B_SET && r.value==12288,"X016 center wraps");
    m.original=8192;
    Verify(send(false,18)==YR_B_SET && r.value==20480,"X016 moving arc");
    Verify(send(false,1)==YR_B_SET && r.value==24576,"X016 no projected fire permission");
    d.brightness=10000;
    Verify(send(false,18)==YR_B_SET && r.value==12288,"X016 cross center first");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,105,"P06BAD");
    d.flags=2;
    Verify(send(true,10)==YR_B_PASS && send(false,10)==YR_B_PASS,"N130 excessive geometry");
    Verify(send(false,2)==YR_B_SET && r.value,"N131 map override despite invalid geometry");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,105,"NoArt");
    Verify(send(false,2)==YR_B_PASS && send(true,10)==YR_B_PASS,"mount rebind removes row");
}
