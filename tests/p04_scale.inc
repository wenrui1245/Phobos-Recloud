// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto readOriginal=ops.effect_layer;
    const auto onlyWeapon=word(module.user);
    static int bad=0,reads=0;
    ops.effect_layer=[](const YR_TechnoRefV1*,int i,YR_BLayerV1* row)->int32_t {
        ++reads;
        row->count=(bad==2 && i==1) ? 1 : 2;
        if (i<0) {
            if (bad==1) row->struct_size=sizeof(*row)-1;
            return 1;
        }
        auto& info=*reinterpret_cast<YR_BLayerInfoV1*>(row);
        info.state=YR_B_LIVE_LAYER;
        if (bad==3 && i==1) row->struct_size=sizeof(*row);
        if (bad!=4 || i!=1) strcpy_s(row->name,"Aura");
        return 1;
    };
    const auto publish=[&](int damage) {
        bad=damage;reads=0;
        air[15](module.user,&picture,&reply);
        return word(module.user);
    };
    const auto active=publish(0);
    Verify(active!=onlyWeapon && reads==3,"X062 two live layers in committed event");
    Verify(publish(2)==onlyWeapon && reads==3,"X062 inconsistent layer count invalidates only AE scale");
    Verify(publish(0)==active && publish(1)==onlyWeapon && reads==1,"X062 short count stops before row reads");
    Verify(publish(0)==active && publish(3)==onlyWeapon,"X062 short second row drops the partial product");
    Verify(publish(0)==active && publish(4)==onlyWeapon,"X062 empty layer ID cannot publish a partial product");
    const auto valid=picture;
    picture.actor.id=0;
    Verify(publish(0)==onlyWeapon && !reads,"X062 invalid recipient rejected without a query");
    picture=valid;picture.tick=-1;
    Verify(publish(0)==onlyWeapon && !reads,"X062 negative frame rejected without a query");
    picture=valid;picture.stage=YR_B_PIVOT;picture.tick=104;picture.kind=1;
    Verify(air[17](module.user,&picture,&reply)==YR_B_SET && reply.dx==500 &&
        word(module.user)==onlyWeapon && !reads,"X062 warhead-only muzzle survives failed publication");
    picture=valid;
    ops.effect_layer=readOriginal;
}
