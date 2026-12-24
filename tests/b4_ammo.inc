// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto beforeActor=ops.actor;
    const auto beforeFacts=ops.target_facts;
    static int verses,expired;
    expired=0;verses=1;
    ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* base)->int32_t {
        if (base->struct_size<sizeof(YR_BActorStateV1) || expired) return 0;
        auto& cur=*reinterpret_cast<YR_BActorStateV1*>(base);
        cur.maximum=100;cur.active=1;base->strength=50;base->ammo=3;base->owner={3,4,19};return 1;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* r)->int32_t {
        if (r->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        r->owner={3,4,19};
        reinterpret_cast<YR_BTargetDetailsV1*>(r)->verses_nonzero=verses;return 1;
    };
    YR_BEventV1 ev{sizeof(ev)};ev.owner={1,2,19};ev.type_index=92;ev.stage=YR_B_BLAST_DEPTH;
    YR_BReplyV1 a{sizeof(a)};
    Verify(ammoEffectsHooks[0](module.user,&ev,&a)==YR_B_SET && a.value==2,"cylindrical underground hit");
    auto& h=ev.data.impact_ammo;h={};h.warhead=92;h.spread=1;
    auto run=[&](bool field,int kind) {
        ev.stage=field ? YR_B_FIELD_AMMO : YR_B_IMPACT_AMMO;ev.kind=kind;a={sizeof(a)};
        return ammoEffectsHooks[field ? 1 : 2](module.user,&ev,&a);
    };
    Verify(run(true,YR_B_FIELD_QUERY)==YR_B_SET && a.value==YR_B_FIELD_CYLINDER,"opt in once");
    ev.target={19,45,9,YR_TECHNO_UNIT};h.capacity=10;h.recipient={3,4,19};ev.original=3;
    Verify(run(true,YR_B_FIELD_CYLINDER)==YR_B_SET && a.value==10,"positive clamp without overflow");
    Verify(run(false,YR_B_AREA_HIT)==YR_B_PASS,"no duplicate native area path");
    h.spread=0;h.projectile={64,0,999};
    Verify(run(false,YR_B_POINT_HIT)==YR_B_PASS,"exact quarter-cell not included");
    h.projectile.x=63;
    Verify(run(false,YR_B_POINT_HIT)==YR_B_SET && a.value==10,"horizontal tolerance");
    expired=1;
    Verify(run(false,YR_B_POINT_HIT)==YR_B_PASS,"retired during nested event");
    expired=0;verses=0;
    Verify(run(false,YR_B_POINT_HIT)==YR_B_PASS,"raw zero versus");
    verses=1;h.warhead=91;
    Verify(run(false,YR_B_POINT_HIT)==YR_B_PASS && run(false,YR_B_CONTACT)==YR_B_PASS,"receive needs nonzero damage");
    h.damage=-1;
    Verify(run(false,YR_B_CONTACT)==YR_B_SET && a.value==0,"negative contact clamps once");
    h.recipient.id=5;
    Verify(run(false,YR_B_CONTACT)==YR_B_PASS,"owner changed");
    ops.actor=beforeActor;ops.target_facts=beforeFacts;
}
