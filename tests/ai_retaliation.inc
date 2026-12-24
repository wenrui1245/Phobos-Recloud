// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_PROVOKE;e.kind=YR_B_RESPONSE_RETALIATE;e.type_index=93;
    e.owner={2,41,19};e.actor={19,46,11,YR_TECHNO_INFANTRY};
    e.target={19,47,42,YR_TECHNO_BUILDING};e.original=e.current=1;
    const auto ask=[&](int code) {
        YR_BReplyV1 r{sizeof(r),1};
        e.kind=code;
        const auto ret=provoke(module.user,&e,&r);
        Verify((ret==YR_B_PASS && r.value==1) || (ret==YR_B_SET && !r.value),"retaliation decision");
        return ret==YR_B_SET;
    };
    const auto denied=[&]{return ask(YR_B_RESPONSE_RETALIATE);};
    const auto before=word(module.user);
    Verify(provoke && denied(),"AI infantry and opted-in warhead");
    e.actor.kind=YR_TECHNO_UNIT;
    Verify(denied() && !ask(YR_B_RESPONSE_ALERT) && !ask(YR_B_RESPONSE_BASE) &&
        !ask(YR_B_RESPONSE_TAG),"AI vehicle, alarms and tags");
    e.instance=1;Verify(!denied(),"player and campaign-controlled owner");
    e.instance=-1;Verify(!denied(),"unknown owner control");
    e.type_index=91;
    Verify(!denied(),"F185 invalid control");
    const auto silent=[&] {return denied() && ask(YR_B_RESPONSE_ALERT) &&
        ask(YR_B_RESPONSE_BASE) && ask(YR_B_RESPONSE_TAG);};
    e.instance=0;Verify(silent(),"F185 AI four responses");
    e.instance=1;Verify(silent(),"F185 player four responses");
    Verify(!ask(0) && !ask(YR_B_RESPONSE_ALERT+1),"F185 unknown response");
    e.original=0;Verify(!denied(),"F185 retain original veto");e.original=1;
    e.current=0;Verify(!denied(),"F185 retain earlier veto");e.current=1;
    YR_BReplyV1 shortResult{sizeof(YR_BReplyV1)-1,1};
    Verify(provoke(module.user,&e,&shortResult)==YR_B_PASS && shortResult.value==1,
        "F185 short reply unchanged");
    e.instance=0;e.type_index=90;Verify(!denied(),"F185 native warhead");
    e.type_index=3;Verify(!denied(),"ordinal is not a runtime ID");
    e.type_index=93;e.current=0;Verify(!denied(),"retain existing veto");
    e.current=1;e.owner.generation=20;Verify(!denied(),"different world");
    e.owner.generation=19;e.actor.registration=0;Verify(!denied(),"invalid victim");
    e.actor.registration=46;--e.struct_size;Verify(!denied(),"short event");++e.struct_size;
    Verify(denied() && word(module.user)==before,"no persistent change");
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(!denied(),"clear suppressions");
    e.type_index=91;Verify(!denied(),"F185 reset");
    enableSuppression=false;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(silent(),"F185 independent of AI suppression");
    e.type_index=93;Verify(!denied(),"new rules do not inherit suppression");
    enableSuppression=true;
}
