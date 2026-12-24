// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(cueHooks[0] && cueHooks[1],"local cue subscriptions");
    module.clear(module.user);
    auto before=word(module.user);
    std::vector<uint8_t> first(module.state_size),second(module.state_size);
    Verify(module.save(module.user,first.data(),module.state_size),"pre-cue save");
    YR_BEventV1 e{sizeof(e)};
    YR_BHouseV1 me{1,2,19},enemy{3,4,19};
    YR_BKillV1 loss{};
    e.actor={19,34,10,YR_TECHNO_UNIT};
    auto score=[&](int tick,bool own,int points,const char* type,bool ally=false) {
        e.stage=YR_B_LOCAL_LOSS;e.tick=tick;e.owner=own ? enemy:me;
        loss={};loss.victim=own ? me:enemy;loss.points=points;loss.victim_allies=ally ? 8:0;
        loss.veteran_rank=2;loss.mind_controlled=1;
        e.data.local_loss={&loss,me,type,0};
        Verify(cueHooks[0](module.user,&e,nullptr)==YR_B_PASS,"local loss is read only");
    };
    YR_BReplyV1 r{};
    auto cue=[&](int tick,int observer=0) {
        e.stage=YR_B_LOCAL_CUE;e.tick=tick;e.owner=me;
        e.data.notice={me,YR_B_SELF,0,observer,0,"House"};r={sizeof(r)};
        return cueHooks[1](module.user,&e,&r)==YR_B_SET ? r.value:0;
    };
    score(3,true,80,"ANY",true);
    Verify(!cue(3),"allied losses ignored");
    score(4,true,32,"ANY");
    Verify(cue(4)==1 && !strcmp(r.notice->theme,"Front") && !cue(4),"enter combat only once");
    Verify(cue(5)==1 && !strcmp(r.notice->theme,"Retreat"),"losing by casualty ratio");
    score(6,false,40,"ANY");
    Verify(cue(6)==1 && !strcmp(r.notice->theme,"Front"),"leave losing");
    score(7,false,1,"SOME");
    Verify(cue(7)==1 && !strcmp(r.notice->theme,"Victory"),"type triumph overrides combat");
    Verify(module.save(module.user,second.data(),module.state_size) && first==second && word(module.user)==before,
        "cue state excluded from save image and simulation digest");
    Verify(cue(60)==2 && !r.notice && !cue(61),"elapsed frames and provider stop once");
    score(62,false,19,"ANY");
    Verify(cue(62)==1 && cue(63,1)==2,"observer resets a playing cue");
    score(64,false,22,"ANY");Verify(cue(64)==1,"start again");
    ++me.generation;Verify(!cue(65),"generation change discards local counters");
    module.clear(module.user);
}
