// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 d{sizeof(d),YR_B_GUARD_MODE};
    d.actor={19,100,74,YR_TECHNO_UNIT};d.type_index=74;d.original=d.current=1;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,74,"P05Guard");
    auto guard=[&](int mode,int human) {
        d.data.guard={mode,human,1};answer.value=-7;
        int code=p05Guard ? p05Guard(module.user,&d,&answer) : -1;
        return code==YR_B_SET ? answer.value : code==YR_B_PASS && answer.value==-7 ? -1 : -2;
    };
    Verify(guard(1,1)==-1 && guard(63,1)==-1 && guard(126,1)==-1 && guard(2,1)==0,"F114 restricted modes");
    Verify(guard(3,0)==-1 && guard(3,1)==0 && guard(127,1)==-1,"F114 AI clear and invalid map");
    d.current=0;
    Verify(guard(2,1)==-1,"F114 no promotion of veto");
    d.stage=YR_B_ORDER_POLICY;d.data.order_policy={};d.target={19,101,75,YR_TECHNO_UNIT};
    auto& o=d.data.order_policy;o.health=80;o.estimated=0;o.human=1;
    auto predict=[&](int kind,int n=0) {
        d.kind=kind;d.original=d.current=n;answer.value=-7;
        int code=air[7](module.user,&d,&answer);
        return code==YR_B_SET ? answer.value : code==YR_B_PASS && answer.value==-7 ? -1 : -2;
    };
    Verify(predict(YR_B_POLICY_ESTIMATE,1)==0 && predict(YR_B_POLICY_DEPLETED)==1,"X056 skip acquisition deduction");
    Verify(predict(YR_B_POLICY_SCORE,259)==25 && predict(YR_B_POLICY_SCORE,9)==0,"X056 one tenth");
    const auto old=reader.read_relation;
    static uint32_t relation=YR_HOUSE_KNOWN;
    reader.read_relation=[](const YR_TechnoRefV1*,const YR_TechnoRefV1*,YR_HouseRelationV1* rel)->int32_t {
        rel->flags=relation;return YR_TECHNO_OK;
    };
    Verify(predict(YR_B_POLICY_DROP)==1,"X056 drop hostile");
    relation|=YR_HOUSE_ALLY;
    Verify(predict(YR_B_POLICY_DROP)==-1,"X056 keep ally after capture");
    reader.read_relation=nullptr;
    Verify(predict(YR_B_POLICY_DROP)==-1,"X056 missing relation");
    reader.read_relation=old;
    ++d.target.generation;
    Verify(predict(YR_B_POLICY_SCORE,259)==-1,"X056 generation mismatch");
    d.target={};o.context=YR_B_SCAN_PREDICTED;
    Verify(predict(YR_B_POLICY_RESCAN)==1,"X055 predicted loss rescan");
    o.human=0;
    Verify(predict(YR_B_POLICY_RESCAN)==-1,"X055 no AI rescan");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,74,"P05Off");
    d.target={19,101,75,YR_TECHNO_UNIT};
    Verify(predict(YR_B_POLICY_SCORE,259)==-1 && predict(YR_B_POLICY_ESTIMATE,1)==0,"X056 strong only after conversion");
    d.stage=YR_B_GUARD_MODE;d.current=d.original=1;
    Verify(guard(2,1)==-1,"F114 clear on rebind");
}
