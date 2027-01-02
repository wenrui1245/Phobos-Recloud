// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 ev{sizeof(ev)};
    ev.actor={19,44,8,YR_TECHNO_UNIT};ev.target={19,45,9,YR_TECHNO_UNIT};
    ev.type_index=93;ev.stage=YR_B_HIT_POLICY;
    auto& h=ev.data.hit_policy;
    h.warhead="POWER";h.amount=-12;
    YR_BReplyV1 out{};
    auto hit=[&](int kind) {
        ev.kind=kind;out={sizeof(out)};
        return air[36](module.user,&ev,&out)==YR_B_SET ? out.value : -1;
    };
    Verify(hit(YR_B_POLICY_FOOTPRINT)==YR_B_POLICY_MERGE,"aggregate footprint before armor");
    Verify(hit(YR_B_POLICY_DIRECT)==YR_B_POLICY_SINGLE && out.dx==64,"single victim snap radius");
    h.health=25;h.maximum=100;h.source_health=50;h.source_maximum=100;h.relation=1;
    h.projectile=99;
    Verify(hit(YR_B_POLICY_SHRAPNEL)==YR_B_POLICY_DENY && hit(YR_B_POLICY_PROJECTILE)==-1,
        "shrapnel respects parent threshold without denying impact");
    h.projectile=100;
    Verify(hit(YR_B_POLICY_SHRAPNEL)==-1,"projectile opts out of shrapnel threshold");
    h.projectile=0;
    Verify(hit(YR_B_POLICY_RECEIVE)==YR_B_POLICY_DENY,"lower bound excluded");
    Verify(hit(YR_B_POLICY_EFFECTS)==YR_B_POLICY_DENY && hit(YR_B_POLICY_AREA)==-1,
        "health threshold excludes shield and AE effects without suppressing the blast");
    h.health=75;
    Verify(hit(YR_B_POLICY_EFFECTS)==-1,"effect upper bound allows effects without scaling damage");
    Verify(hit(YR_B_POLICY_RECEIVE)==(YR_B_POLICY_SCALE|YR_B_POLICY_KEEP_ONE) && out.vx==2.5,
        "upper bound included and health before owner multiplier");
    h.health=76;
    Verify(hit(YR_B_POLICY_RECEIVE)==YR_B_POLICY_DENY,"above threshold");
    h.health=50;h.berserk=1;h.relation=2;
    Verify(hit(YR_B_POLICY_RECEIVE)==(YR_B_POLICY_SCALE|YR_B_POLICY_KEEP_ONE) && out.vx==.75,"berserk allied hit");
    h.harmless=1;
    Verify(hit(YR_B_POLICY_RECEIVE)==YR_B_POLICY_DENY,"harmless immune");
    Verify(hit(YR_B_POLICY_AREA)==-1,"ownerless area keeps native house eligibility");
    ev.owner={1,2,19};
    Verify(hit(YR_B_POLICY_AREA)==YR_B_POLICY_DENY && hit(YR_B_POLICY_PROJECTILE)==-1,
        "deny only the harmless area recipient, not the detonation");
    ev.owner={};h.harmless=0;h.asleep=1;
    Verify(hit(YR_B_POLICY_AREA)==-1,"sleep is distinct and multipliers are receive-only");
    h.asleep=0;h.neutral=1;
    Verify(hit(YR_B_POLICY_RECEIVE)==YR_B_POLICY_DENY,"neutral immune");
    h.neutral=0;ev.type_index=94;
    Verify(hit(YR_B_POLICY_RECEIVE)==YR_B_POLICY_DENY,"invoker only");
    Verify(hit(YR_B_POLICY_AREA)==YR_B_POLICY_DENY && hit(YR_B_POLICY_PROJECTILE)==-1,
        "invoker-only does not cancel a blast centered on another object");
    ev.actor.generation=20;
    Verify(hit(YR_B_POLICY_AREA)==-1,"reject stale source facts without overriding native policy");
    ev.actor.generation=19;h.self=1;
    Verify(hit(YR_B_POLICY_AREA)==-1 && hit(YR_B_POLICY_RECEIVE)==-1,"self retains native eligibility");
    auto firer=ev.actor;ev.actor={};
    Verify(hit(YR_B_POLICY_RECEIVE)==YR_B_POLICY_DENY,"lost invoker default");
    ev.type_index=93;h.self=0;
    Verify(hit(YR_B_POLICY_RECEIVE)==(YR_B_POLICY_SCALE|YR_B_POLICY_KEEP_ONE) && out.vx==.5,
        "nested or expired source does not leak previous berserk bonus");
    ev.type_index=92;h.relation=3;
    Verify(hit(YR_B_POLICY_RECEIVE)==(YR_B_POLICY_SCALE|YR_B_POLICY_KEEP_ONE|YR_B_POLICY_KEEP_ZERO) &&
        out.vx==0.,"zero factor preserves sign of nonzero damage");
    h.amount=0;
    Verify(hit(YR_B_POLICY_RECEIVE)==-1,"true zero remains zero");
    h.amount=-12;ev.type_index=93;
    ev.actor=firer;ev.stage=YR_B_TEMPORAL_STEP;out={sizeof(out)};
    Verify(warheadHooks[1](module.user,&ev,&out)==YR_B_SET && out.value==3,"temporal defenses and verses");
    ev.stage=YR_B_ROCK;ev.actor={};ev.target={};ev.original=77;
    ev.data.scene={};ev.data.scene.type_name="POWER";out={sizeof(out)};
    Verify(warheadHooks[0](module.user,&ev,&out)==YR_B_STOP && out.vx==1.5,"unowned rocker override");
    ev.stage=YR_B_SIGNED_ARMOR;ev.type_index=-1;ev.data.signed_damage={-10,93,1,70};
    Verify(warheadHooks[2](module.user,&ev,&out)==YR_B_PASS,"old host no generation with exceptions");
    ev.owner={-1,-1,19};
    Verify(warheadHooks[2](module.user,&ev,&out)==YR_B_SET && out.value==1,"negative armor in unowned native event");
    ev.data.signed_damage.warhead=92;
    Verify(warheadHooks[2](module.user,&ev,&out)==YR_B_PASS,"per-warhead armor opt-out");
    ev.data.signed_damage.warhead=93;
    ev.data.signed_damage.amount=10;
    Verify(warheadHooks[2](module.user,&ev,&out)==YR_B_PASS,"positive damage unchanged");
}
