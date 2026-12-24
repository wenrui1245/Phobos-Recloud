// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto saved=e;
    ++e.target.registration;
    Verify(ask(38,YR_B_HIT_CHANGE,2)==YR_B_PASS,"retired target cannot receive a ring");
    e=saved;
    e.owner.slot++;
    Verify(ask(38,YR_B_HIT_CHANGE,2)==YR_B_PASS,"ring rejected after nested transfer");
    e=saved;
    e.owner.generation++;
    Verify(ask(38,YR_B_HIT_CHANGE,2)==YR_B_PASS,"ring cannot use a stale source");
    e=saved;
    e.actor={7,21,34,YR_TECHNO_UNIT};
    e.type_index=91;
    Verify(ask(37,YR_B_HIT_RELEASE,7)==YR_B_PASS,"cross-session release");
    e.type_index=92;e.instance=0;
    Verify(ask(38,YR_B_HIT_CHANGE,3)==YR_B_PASS,"cross-session conversion");
    e=saved;
    e.type_index=91;e.data.hit_policy.victim.id++;
    Verify(ask(37,YR_B_HIT_RELEASE,7)==YR_B_PASS,"nested capture changed owner");
    e=saved;
    Verify(ask(38,YR_B_HIT_CHANGE,2)==YR_B_SET && answer.value==1,"outer ring after declined nested hit");
    capturedForRing=false;
}
