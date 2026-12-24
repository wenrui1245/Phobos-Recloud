// SPDX-License-Identifier: GPL-3.0-or-later
{
    using D=PhobosAI::TemporaryDefense;
    using R=D::Result;
    static int calls,code,product,sales;
    static unsigned action,state;
    static bool truncated;
    calls=sales=0;code=1;product=24;state=YR_BUILD_ACTIVE;truncated=false;
    YR_ActionsV1 api{sizeof(api)};
    api.build_order=[](uint64_t token,const YR_BuildOrderV1* r,YR_BuildResultV1* out)->int32_t {
        Check(token==456 && r->struct_size==sizeof(*r) && out->struct_size==sizeof(*out) &&
            r->owner.generation==66 && r->owner.slot==2 && r->owner.id==10 && r->building==4 &&
            r->expected_id==(r->action==YR_BUILD_BEGIN ? 0:24));
        action=r->action;
        ++calls;
        if (action==YR_BUILD_PLACE) Check(r->cell.x==17 && r->cell.y==12 && !r->cell.layer);
        if (truncated) --out->struct_size;
        out->product_id=product;out->state=state;out->progress=15;
        return code;
    };
    D::Ticket t{{66,2,10},4,0,7};
    D::View v{10,10,-1,true,true,false,true,true,true,false,{17,12,0}};
    D::Type type{4,150,3,true,true,true,true,true,true};
    Check(!D::prefer(type,150,3,6) && D::prefer(type,150,4,6) &&
        !D::prefer(type,149,4,6) && !D::prefer(type,-1,-1,2));
    PhobosAI::Spacing rules;
    const auto begin=[&] {return D::begin(&api,456,t,v,rules,type,3,2150,true,false);};
    Check(begin().result==R::None);rules.reactive=true;
    api.struct_size=offsetof(YR_ActionsV1,build_order);Check(begin().result==R::None);
    api.struct_size=sizeof(api);v.compatible=false;Check(begin().result==R::None);
    v.compatible=true;v.responded=true;Check(begin().result==R::None);
    v.responded=false;type.ordinary=false;Check(begin().result==R::None);
    type.ordinary=true;Check(!calls);
    auto receipt=begin();
    Check(calls==1 && action==YR_BUILD_BEGIN && receipt.result==R::Active && receipt.id==24);
    t.product=receipt.id;
    Check(begin().result==R::None && D::query(&api,0,t).result==R::None && calls==1);
    const auto query=[&] {return D::query(&api,456,t);};
    code=YR_SIM_EXPIRED;Check(query().result==R::Expired);
    code=YR_SIM_DENIED;Check(query().result==R::None);
    code=1;truncated=true;Check(query().result==R::Uncertain);
    truncated=false;product=25;Check(query().result==R::Uncertain);
    product=24;receipt=query();
    Check(receipt.result==R::Active && receipt.progress==15 && action==YR_BUILD_QUERY);
    const auto queried=t;
    const auto advance=[&] {return D::advance(&api,456,t,queried,receipt,v,rules);};
    const int before=calls;
    v.operational=false;t.wave++;Check(advance().result==R::None);t.wave--;
    ++t.owner.id;Check(advance().result==R::None);--t.owner.id;
    ++t.owner.generation;Check(advance().result==R::None);--t.owner.generation;
    ++t.product;Check(advance().result==R::None && calls==before);--t.product;
    state=YR_BUILD_PAUSED;receipt=advance();
    Check(receipt.result==R::Paused && action==YR_BUILD_PAUSE);
    v.operational=true;state=YR_BUILD_ACTIVE;receipt=advance();
    Check(receipt.result==R::Active && action==YR_BUILD_RESUME);
    state=YR_BUILD_READY;receipt=query();
    v.readySince=10;v.now=610;
    Check(advance().result==R::None);
    v.hasSite=true;v.site.layer=1;Check(advance().result==R::None);
    v.site.layer=0;code=YR_SIM_REJECTED;
    Check(advance().result==R::Rejected && action==YR_BUILD_PLACE);
    code=1;state=YR_BUILD_PLACED;
    Check(advance().result==R::Placed && action==YR_BUILD_PLACE);
    // Independent snapshots of timeout and withdrawal.
    state=YR_BUILD_EMPTY;product=-1;v.now=611;
    Check(advance().result==R::Cancelled && action==YR_BUILD_CANCEL);
    v.visible=false;v.now=309;Check(advance().result==R::None);
    ++v.now;Check(advance().result==R::Cancelled && action==YR_BUILD_CANCEL);
    YR_BOperationsV1 ops{sizeof(ops)};
    ops.production=[](uint64_t token,const YR_BProductionV1* r,YR_BProductionStateV1* out)->int32_t {
        Check(token==456 && r->action==YR_B_AI_SELL && r->struct_size==sizeof(YR_BSaleV1) &&
            r->owner.slot==2 && r->owner.generation==66 && r->owner.id==10 &&
            r->kind==YR_TECHNO_BUILDING && r->index==4 && r->expected_id==24 &&
            reinterpret_cast<const YR_BSaleV1*>(r)->subject.registration==123);
        ++sales;out->result=code;return code;
    };
    YR_TechnoRefV1 tower{66,123,24,YR_TECHNO_BUILDING};
    const auto sell=[&](bool requested) {return D::sell(&ops,456,t,tower,true,true,true,requested);};
    ops.struct_size=offsetof(YR_BOperationsV1,production);Check(sell(false).result==R::None);
    ops.struct_size=sizeof(ops);tower.id++;Check(sell(false).result==R::None);tower.id--;
    Check(!sales && sell(false).result==R::SaleSubmitted && sales==1);
    Check(sell(true).result==R::None && sales==1);
    code=YR_SIM_EXPIRED;Check(sell(false).result==R::Expired);
}
