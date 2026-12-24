// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 policy{sizeof(policy)};
    policy.stage=YR_B_ECONOMY;policy.owner={1,2,19};policy.original=1;
    policy.actor={19,155,39,YR_TECHNO_BUILDING};policy.type_index=34;
    const auto blocked=[&](int code) {
        policy.kind=code;
        YR_BReplyV1 response{sizeof(response)};response.value=1;
        return air[46](module.user,&policy,&response)==YR_B_SET && !response.value;
    };
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,34,"Retained");
    Verify(blocked(YR_B_ECON_CAPTURE_SELL),"general no-sale rule");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,34,"Auction");
    Verify(!blocked(YR_B_ECON_CAPTURE_SELL),"per-building sale enabled and old override invalidated");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,34,"StandDown");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,34,"Available");
    policy.actor.kind=YR_TECHNO_INFANTRY;
    Verify(blocked(YR_B_ECON_DEFEND),"idle infantry excluded");
    policy.actor.kind=YR_TECHNO_UNIT;
    Verify(!blocked(YR_B_ECON_DEFEND),"same slot different category");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,34,"StandDown");
    Verify(blocked(YR_B_ECON_DEFEND) && !blocked(YR_B_ECON_CAPTURE_SELL),"unit excluded only for defence");
    policy.actor.generation=18;
    Verify(!blocked(YR_B_ECON_DEFEND),"stale reference ignored");
    policy.actor.generation=19;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,34,"Available");
    Verify(!blocked(YR_B_ECON_DEFEND),"restored after rebind");
}
