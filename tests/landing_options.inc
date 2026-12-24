// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 e{sizeof(e)};YR_BReplyV1 r{};
    const auto send=[&](unsigned stage) {
        e.stage=stage;r={sizeof(r)};
        return visual[stage] ? visual[stage](module.user,&e,&r) : -100;
    };
    e.kind=YR_B_ANIMATION;e.type_index=0;e.owner={0,2,19};
    e.original=1;
    Verify(send(YR_B_CRATER)==YR_B_SET && !r.value,"preserve crater resource");
    Verify(send(YR_B_EXTRA_SHADOW)==YR_B_SET && !r.value,"suppress ground copy");
    e.original=0;
    Verify(send(YR_B_LAYER)==YR_B_SET && r.value,"follow owner layer");
    e.data.scene.layer=3;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_SET && r.landing &&
        r.landing->flags==YR_B_RANDOM_SPLASH && r.landing->wake_count==2 && r.landing->wakes[0]==1 &&
        r.landing->splash_count==3 && !r.landing->splashes[1],"meteor explicit forward references");
    e.data.scene.layer=0;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_PASS,"dry impact unchanged");
    e.kind=YR_B_DEBRIS;e.data.scene.type_name="debris1";e.data.scene.layer=1;e.data.scene.frame=1;
    const int previousDefault=landingDefault;
    landingDefault=-1;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_PASS,"no synthetic projectile");
    landingDefault=0;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_SET && r.landing &&
        r.landing->flags==(YR_B_FULL_BLAST|YR_B_EXPLODE_WATER) && !r.landing->projectile,
        "F170 valid zero default projectile on water");
    landingDefault=9;e.kind=YR_B_ANIMATION;e.type_index=1;e.data.scene.layer=0;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_SET && r.landing &&
        r.landing->flags==YR_B_FULL_BLAST && r.landing->projectile==9,
        "F043 current generation native default on dry land");
    e.owner.generation=18;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_PASS,"F043 stale generation");
    e.owner.generation=19;
    const auto priorSize=ops.struct_size;
    ops.struct_size=offsetof(YR_BOperationsV1,asset);
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_PASS,"F043 shortened operations");
    ops.struct_size=priorSize;
    const auto asset=ops.asset;ops.asset=nullptr;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_PASS,"F043 no asset resolver");
    ops.asset=asset;landingDefault=previousDefault;
    e.kind=YR_B_DEBRIS;e.type_index=0;e.data.scene.layer=1;
    e.data.scene.frame=-1;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_SET && r.landing->flags==YR_B_EXPLODE_WATER,"water expire without warhead");
    e.owner.generation=0;
    Verify(send(YR_B_DEBRIS_IMPACT)==YR_B_PASS,"expired impact");
}
