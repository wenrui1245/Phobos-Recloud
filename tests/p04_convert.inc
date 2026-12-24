// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto scene=e;
    const auto savedOwner=reader.read_owner;
    static int lookups=0,result=0;
    reader.read_owner=[](const YR_TechnoRefV1*,YR_OwnerInfoV1* owner)->int32_t {
        ++lookups;
        if (!result) return YR_TECHNO_LIMBO;
        owner->flags=result==1 ? YR_OWNER_NEUTRAL_ID : 0;
        return YR_TECHNO_OK;
    };
    lookups=0;result=0;
    e.data.scene.flags=2;
    Verify(ask(40,YR_B_DELIVERY,2)==YR_B_SET && !answer.value && !lookups,
        "N056 unambiguous enemy conversion remains valid in cargo without owner inspection");
    e.data.scene.resource=0;e.data.scene.flags=8|2;
    Verify(ask(40,YR_B_DELIVERY,2)==YR_B_PASS && lookups==1,"N056 ambiguous passenger cannot assume neutrality");
    e.data.scene.flags=8;result=1;
    Verify(ask(40,YR_B_DELIVERY,2)==YR_B_SET && answer.value==1 && lookups==2,"N056 neutral ally matches");
    result=2;
    Verify(ask(40,YR_B_DELIVERY,2)==YR_B_PASS && lookups==3,"N056 ordinary ally does not match neutral");
    reader.read_owner=nullptr;
    Verify(ask(40,YR_B_DELIVERY,2)==YR_B_PASS,"N056 absent owner reader refuses ambiguous choice");
    e.data.scene.flags=0;e.data.scene.resource=1;
    Verify(ask(40,YR_B_DELIVERY,2)==YR_B_SET && !answer.value,"N056 independent choice with absent owner reader");
    e.owner.slot=-1;
    Verify(ask(40,YR_B_DELIVERY,1)==YR_B_PASS && ask(40,YR_B_DELIVERY,2)==YR_B_PASS,
        "N056 invalid source slot cannot request selection or conversion");
    reader.read_owner=savedOwner;
    e=scene;
}
