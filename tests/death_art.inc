// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,83,"WreckTest");
    YR_BEventV1 e{sizeof(e)};YR_BReplyV1 r{};
    e.actor={19,200,3,YR_TECHNO_UNIT};e.type_index=83;
    auto& p=e.data.scene;
    const auto query=[&](int k,uint32_t stage=YR_B_DEATH_ART) {
        e.kind=k;e.stage=stage;r={sizeof(r)};
        return visual[stage] && visual[stage](module.user,&e,&r)==YR_B_SET ? r.value : -9;
    };
    p.frame=3;p.resource=2;
    Verify(query(1)==1,"multiple caps default limited");
    p.resource=1;
    Verify(query(1)==0 && query(2)==1,"single cap may repeat and max floor");
    p.frame=2;p.palette=2;
    Verify(query(3)==2,"trailing minima clamped");
    p.resource=8;p.facing=0xffff;
    Verify(query(4)==6,"facing selection legacy final slot");
    p.resource=9;
    Verify(query(4)==8,"odd list final slot");
    p.flags=1;
    Verify(query(1,YR_B_DEPLOY_ART)==1 && query(2,YR_B_DEPLOY_ART)==2,"normalized deploy and reverse undo");
    p.flags=0;
    Verify(query(1,YR_B_DEPLOY_ART)==-9,"native deploy unaffected");
    p.flags=3;p.layer=2;e.type_index=0;
    const auto fire=[&](int k){return query(k,YR_B_EXPIRY_FX);};
    Verify(fire(0)==0,"scorch blocked on water");
    p.layer=0;p.frame=0;p.resource=0;
    Verify(fire(0)==3 && fire(1)==500000 && fire(2)==2 && fire(3)==1 && fire(4)==64 && fire(5)==3,"small fire first");
    p.frame=1;
    Verify(fire(1)==1000000 && fire(4)==192,"small fire next");
    p.frame=2;
    Verify(fire(1)==500000 && fire(2)==1 && fire(3)==0 && fire(4)==112,"large fire");
    p.frame=3;
    Verify(fire(3)==-9,"expired emission");
}
