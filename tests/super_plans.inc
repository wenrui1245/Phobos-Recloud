// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(swPlan && swNext && swEligible && swDependency,"super plan subscriptions");
    {
        YR_BEventV1 test{sizeof(test)};
        YR_BReplyV1 response{sizeof(response)};
        test.owner={1,22,6};
        test.stage=YR_B_SW_ELIGIBLE;
        test.current=1;
        test.data.eligibility.tech_level=3;
        const auto query=[&]() {return swEligible(module.user,&test,&response);};
        Verify(query()==YR_B_SET && !response.value && !queries,"tech before count checks");
        test.data.eligibility.tech_level=4;
        Verify(query()==YR_B_SET && queries==2,"no qualifying aux");
        aux=1;
        Verify(query()==YR_B_PASS && queries==4,"virtual aux short circuit and negative check");
        aux=2;
        Verify(query()==YR_B_PASS && queries==7,"mobile aux including absent active");
        neg=1;
        Verify(query()==YR_B_SET && !response.value,"negative trumps aux");
        test.owner.generation=8;
        Verify(query()==YR_B_PASS,"expired query");
        test.owner.generation=6;
        test.current=0;
        Verify(query()==YR_B_PASS,"respect earlier veto");
        test.stage=YR_B_SUPER_DEPENDENCY;
        test.kind=YR_TECHNO_INFANTRY;
        test.data.dependency.delta=-1;
        queries=0;
        Verify(swDependency(module.user,&test,&response)==YR_B_PASS,"different infantry type");
        test.type_index=1;
        Verify(swDependency(module.user,&test,&response)==YR_B_SET && response.value==1 &&
               !queries,"mid-transition requests refresh without count");
    }
    YR_BEventV1 source{sizeof(source)};
    source.owner={1,22,6};
    YR_BReplyV1 result{};
    const auto run=[&](int slot,unsigned stage,int kind) {
        source.stage=stage;source.type_index=slot;source.kind=kind;
        result={sizeof(result)};
        return (stage==YR_B_SUCCESSORS ? swNext:swPlan)(module.user,&source,&result);
    };
    Verify(run(0,YR_B_SW_PLAN,0)==YR_B_STOP && result.count==3 &&
        result.successors[0].index==0 && result.successors[0].action==YR_B_PLAN_STORE &&
        !result.successors[0].flags && result.successors[1].index==1 &&
        result.successors[2].flags==7,"ordered virtual storage repeats last group");
    Verify(run(0,YR_B_SUCCESSORS,1)==YR_B_STOP && result.count==3 &&
        result.successors[0].index==1 && result.successors[1].index==2 &&
        result.successors[2].index==1 && result.successors[2].action==YR_B_SW_FIRE &&
        result.successors[2].flags==YR_B_IGNORE_DESIGNATORS,"default next with duplicate forward refs");
    Verify(run(0,YR_B_SW_PLAN,3)==YR_B_STOP && result.count==1 &&
        result.successors->action==YR_B_PLAN_ADJUST &&
        result.successors->flags==(YR_B_GRANT_ONCE|YR_B_RESET_CHARGE),"reset before ready");
    Verify(run(1,YR_B_SW_PLAN,2)==YR_B_STOP && result.successors->index==0 &&
        result.successors->flags==(YR_B_GRANT_ONCE|YR_B_RESET_NEW),"reset newly granted only");
    Verify(run(2,YR_B_SW_PLAN,0)==YR_B_PASS && run(2,YR_B_SW_PLAN,2)==YR_B_PASS &&
        run(2,YR_B_SUCCESSORS,0)==YR_B_STOP && result.count==1 && result.successors &&
        result.successors[0].index==1 && result.successors[0].action==YR_B_SW_FIRE,
        "decline unavailable plans; Mix parse_indexes keeps RESET before an unknown target");
    Verify(run(1,YR_B_SUCCESSORS,0)==YR_B_STOP && result.value==YR_B_REQUEST_ROLLS &&
        result.count==4 && !result.successors,"one synchronized sample per chance");
    source.original=-1;
    Verify(run(2,YR_B_SW_PLAN,2)==YR_B_PASS && !result.count,"unknown capability is not an opt-in");
    source.original=2;
    Verify(run(2,YR_B_SW_PLAN,2)==YR_B_PASS,"unrelated capability bit");
    source.original=1;
    Verify(run(2,YR_B_SW_PLAN,2)==YR_B_STOP && result.value==YR_B_REQUEST_ROLLS &&
        result.count==1,"opted-in conditional grant reserves one roll");
    double pick=.8;
    source.current=YR_B_ROLLS_READY;
    source.data.rolls={{},1,&pick};
    Verify(run(2,YR_B_SW_PLAN,2)==YR_B_STOP && result.count==1 && result.successors->index==2 &&
        result.successors->flags==(YR_B_GRANT_ONCE|YR_B_READY_NEW),"initial ready only on new grant");
    pick=.1;
    Verify(run(2,YR_B_SW_PLAN,2)==YR_B_STOP && result.count==1 && result.successors->index==0 &&
        result.successors->flags==(YR_B_GRANT_ONCE|YR_B_RESET_NEW),"mixed grant list per-target reset");
    source.original=0;
    Verify(run(2,YR_B_SW_PLAN,2)==YR_B_PASS && !result.count,"lost capability, no partial grant");
    double samples[]={.5,.1,.26,.8};
    source.current=YR_B_ROLLS_READY;
    source.data.rolls={ {},4,samples };
    Verify(run(1,YR_B_SUCCESSORS,0)==YR_B_STOP && result.count==2 &&
        result.successors[0].index==2 && result.successors[1].index==0 &&
        result.successors[0].action==YR_B_SW_STRIKE && result.successors[0].flags==YR_B_IGNORE_INHIBITORS,
        "strict weight boundary, inclusive chance, inherited row, surplus miss and map flags");
    source.data.rolls.count=2;
    Verify(run(1,YR_B_SUCCESSORS,0)==YR_B_PASS && !result.count,"mismatched roll count");
    samples[0]=.1;samples[1]=.85;
    Verify(run(1,YR_B_SW_PLAN,1)==YR_B_STOP && result.count==2 &&
        result.successors[0].index==0 && result.successors[1].index==1 &&
        result.successors[1].flags==8,"weighted group uses winner index");
    samples[1]=1.1;
    Verify(run(1,YR_B_SW_PLAN,1)==YR_B_PASS && !result.count,"invalid sample rejects entire reply");
    source.current=0;
    source.owner.generation=0;
    Verify(run(0,YR_B_SW_PLAN,0)==YR_B_PASS,"no expired owner");
    source.owner.generation=6;
    --source.struct_size;
    Verify(run(0,YR_B_SUCCESSORS,0)==YR_B_PASS,"short super input");
}
