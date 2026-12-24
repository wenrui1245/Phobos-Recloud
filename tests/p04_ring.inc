// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto outer=art;
    art.actor.kind=YR_TECHNO_BUILDING;
    Verify(ring(90)==YR_B_SET && reply.value==1 && ring(91)==YR_B_SET && reply.value==-1,
        "N140 building selects or suppresses art per capture");
    art.target.id=0;
    Verify(ring(90)==YR_B_PASS,"N140 absent controller ID");
    art.target=art.actor;
    Verify(ring(90)==YR_B_PASS,"N140 self-control cannot supply an animation");
    art=outer;art.actor.id=art.instance=0;
    Verify(ring(90)==YR_B_PASS,"N140 missing captive ID");
    art=outer;art.target.kind=YR_TECHNO_BUILDING+1;
    Verify(ring(90)==YR_B_PASS,"N140 invalid controller type");
    art=outer;
    Verify(ring(90)==YR_B_SET && reply.value==1,"N140 valid outer context restored");
}
