// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_spacing.h"
#include "yrpp_a_actions_api.h"
#include "yrpp_b_api.h"
#include <cstddef>

namespace PhobosAI {
// A007 only. No ordinary base node, independent permanent defense order
// or construction queue may be adopted. Inputs are caller-owned snapshots.
// The owner must reconcile receipts against its current wave after reentry.
struct TemporaryDefense {
    struct Type {
        int index,cost,level;
        bool sideDefense,ordinary,canBuild,poweredBuilder,countersEnemy,armed;
    };
    static bool prefer(Type t,int selectedCost,int selectedLevel,int maxLevel) noexcept {
        if (t.index<0 || t.cost<0 || t.level<0 || t.level>maxLevel || !t.sideDefense ||
            !t.ordinary || !t.canBuild || !t.poweredBuilder || !t.countersEnemy || !t.armed)
            return false;
        return selectedCost<0 || t.cost<selectedCost ||
            (t.cost==selectedCost && t.level<selectedLevel);
    }

    struct Ticket {
        YR_WorldHouseV1 owner;
        int building,product;
        uint64_t wave;
        bool valid() const noexcept {
            return wave && owner.generation && owner.id>0 && unsigned(owner.slot)<32 && building>=0;
        }
        bool same(Ticket other) const noexcept {
            return wave==other.wave && owner.generation==other.owner.generation &&
                owner.slot==other.owner.slot && owner.id==other.owner.id &&
                building==other.building && product==other.product;
        }
    };
    struct View {
        int now,lastThreat,readySince;
        bool active,compatible,responded,operational,near,visible,hasSite;
        YR_WorldCellV1 site;
    };
    enum class Result { None, Rejected, Expired, Uncertain, Active, Paused, Ready, Placed, Cancelled, SaleSubmitted };
    struct Receipt {
        Result result;
        int id;
        int progress;
    };
private:
    static Receipt failed(int status) noexcept {
        if (status==YR_SIM_EXPIRED) return {Result::Expired};
        if (status==YR_SIM_REJECTED) return {Result::Rejected};
        return {status==YR_SIM_DENIED || status==YR_SIM_BAD_ARGUMENT ? Result::None:Result::Uncertain};
    }
    static Receipt submit(const YR_ActionsV1* api,uint64_t token,Ticket t,
                          unsigned action,YR_WorldCellV1 cell={}) noexcept {
        if (!api || api->struct_size<offsetof(YR_ActionsV1,build_order)+sizeof(api->build_order) ||
            !api->build_order || !token || !t.valid() || action>YR_BUILD_PLACE ||
            (action==YR_BUILD_BEGIN ? t.product!=0 : t.product<=0) ||
            (action==YR_BUILD_PLACE && (cell.layer || cell.x<0 || cell.y<0))) return {};
        YR_BuildOrderV1 request{sizeof(request),action,t.owner,t.building,t.product,cell};
        YR_BuildResultV1 out{sizeof(out)};
        const auto status=api->build_order(token,&request,&out);
        if (status!=1) return failed(status);
        if (out.struct_size<sizeof(out)) return {Result::Uncertain};
        if (action==YR_BUILD_CANCEL)
            return {out.state==YR_BUILD_EMPTY && out.product_id<=0 ? Result::Cancelled:Result::Uncertain};
        if (out.product_id<=0 || (t.product && out.product_id!=t.product))
            return {Result::Uncertain};
        Result result=Result::Uncertain;
        if (action==YR_BUILD_PLACE) {
            if (out.state==YR_BUILD_PLACED) result=Result::Placed;
        } else if (out.state==YR_BUILD_ACTIVE) result=Result::Active;
        else if (out.state==YR_BUILD_PAUSED) result=Result::Paused;
        else if (out.state==YR_BUILD_READY) result=Result::Ready;
        return {result,out.product_id,out.progress};
    }
public:
    static Receipt query(const YR_ActionsV1* api,uint64_t token,Ticket t) noexcept {
        return submit(api,token,t,YR_BUILD_QUERY);
    }
    static Receipt begin(const YR_ActionsV1* api,uint64_t token,Ticket t,View v,
                         const Spacing& rule,Type type,int level,int balance,bool power,bool attacked) noexcept {
        if (!v.active || !v.compatible || v.responded || !v.operational || !v.visible || !v.near ||
            v.now<0 || type.index!=t.building || !prefer(type,-1,-1,level) ||
            !rule.funds(balance,type.cost,power,attacked)) return {};
        return submit(api,token,t,YR_BUILD_BEGIN);
    }
    // Query and mutation are separate so that a changed product, wave or
    // owner can invalidate the query. Each mutation carries the exact ID.
    static Receipt advance(const YR_ActionsV1* api,uint64_t token,Ticket t,Ticket queried,
                           Receipt observed,View v,const Spacing& rule) noexcept {
        if (!t.same(queried) || t.product<=0 || observed.id!=t.product ||
            !v.active || !v.compatible || !rule.reactive || v.lastThreat<0 ||
            v.now<v.lastThreat || (observed.result!=Result::Active &&
                observed.result!=Result::Paused && observed.result!=Result::Ready)) return {};
        if (!v.visible || (!v.near && v.now-v.lastThreat>120))
            return rule.release(v.now,v.lastThreat,false) ? submit(api,token,t,YR_BUILD_CANCEL):Receipt{};
        if (!v.operational)
            return observed.result==Result::Active ? submit(api,token,t,YR_BUILD_PAUSE):Receipt{};
        if (observed.result==Result::Paused) return submit(api,token,t,YR_BUILD_RESUME);
        if (observed.result!=Result::Ready || !v.near) return {};
        // A candidate has already passed coverage, identity, spacing and
        // normal placement tests. A rejection retains the paid product.
        if (v.readySince<0 || v.now<v.readySince) return {};
        if (v.now-v.readySince>600) return submit(api,token,t,YR_BUILD_CANCEL);
        return v.hasSite ? submit(api,token,t,YR_BUILD_PLACE,v.site):Receipt{};
    }
    static Receipt sell(const YR_BOperationsV1* api,uint64_t token,Ticket t,YR_TechnoRefV1 tower,
                        bool temporary,bool active,bool quiet,bool submitted) noexcept {
        if (!temporary || !active || !quiet || submitted || !token || !t.valid() ||
            !api || api->struct_size<offsetof(YR_BOperationsV1,production)+sizeof(api->production) ||
            !api->production || !tower.registration || tower.generation!=t.owner.generation ||
            tower.kind!=YR_TECHNO_BUILDING || tower.id<=0 || tower.id!=t.product) return {};
        YR_BSaleV1 req{{sizeof(req),YR_B_AI_SELL,{t.owner.slot,t.owner.id,t.owner.generation},
            YR_TECHNO_BUILDING,t.building,0,0,t.product},tower};
        YR_BProductionStateV1 out{sizeof(out)};
        const auto status=api->production(token,&req.base,&out);
        if (status!=1) return failed(status);
        return {out.struct_size>=sizeof(out) && out.result==1 ? Result::SaleSubmitted:Result::Uncertain,t.product};
    }
};
}
