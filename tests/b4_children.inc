// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto ev=born;ev.type_index=99;ev.data.flight={};
    YR_BReplyV1 a{};
    auto run=[&](int i,int stage) {
        ev.stage=stage;a={sizeof(a)};
        return childrenHooks[i](module.user,&ev,&a);
    };
    auto& f=ev.data.flight;f.weapon=80;f.warhead=90;f.weapon_name="gun";
    Verify(run(0,YR_B_SPLIT_TARGETS)==YR_B_PASS,"unrelated kind does not request split policy");
    ev.kind=-1;
    Verify(run(0,YR_B_SPLIT_TARGETS)==YR_B_SET && a.value==2,"split uses weapon AAOnly");
    ev.type_index=100;
    Verify(run(0,YR_B_SPLIT_TARGETS)==YR_B_SET && a.value==1,"split uses parent AA");
    ev.kind=YR_B_AIRBURST_CHILD;
    Verify(run(2,YR_B_SECONDARY)==YR_B_SET && a.value==63,"effects after child acceptance");
    f.weapon_name="short";
    Verify(run(2,YR_B_SECONDARY)==YR_B_SET && a.value==15,"conflict never borrows last parent");
    ev.kind=100;
    Verify(run(3,YR_B_AIRBURST_FX)==YR_B_STOP && a.value==63,"actual parent enables effects despite shared child");
    ev.kind=101;
    Verify(run(3,YR_B_AIRBURST_FX)==YR_B_STOP && a.value==15,"other parent suppresses report and muzzle");
    ev.kind=-1;
    Verify(run(3,YR_B_AIRBURST_FX)==YR_B_PASS,"no parent uses legacy route once");
    ev.kind=YR_B_DISPERSE_CHILD;
    Verify(run(2,YR_B_SECONDARY)==YR_B_SET && a.value==63,"Disperse always includes report and muzzle");
    f.warhead=-1;
    Verify(run(2,YR_B_SECONDARY)==YR_B_PASS,"Malformed disperse child does not request effects");
    f.warhead=90;ev.kind=YR_B_PAYLOAD_CHILD;
    Verify(run(2,YR_B_SECONDARY)==YR_B_PASS,"Generic payload remains independent");
    ev.kind=YR_B_FRAGMENT_CHILD;f.weapon_name="gun";
    Verify(run(2,YR_B_SECONDARY)==YR_B_SET && a.value==15,"fragment visuals only");
    ev.type_index=99;ev.target={19,44,8,YR_TECHNO_BUILDING};
    auto& hit=ev.data.fragment;hit={ev.target,80,90,0,1,1,1,0,2,1.};
    Verify(run(1,YR_B_FRAGMENT)==YR_B_SET && !a.value,"no bounce onto initial building");
    hit.initial.registration++;
    Verify(run(1,YR_B_FRAGMENT)==YR_B_PASS,"different registration");
    hit.versus=0.;
    Verify(run(1,YR_B_FRAGMENT)==YR_B_SET && !a.value,"exact shield immunity");
}
