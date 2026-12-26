// SPDX-License-Identifier: GPL-3.0-or-later
// Conditional acquisition only. Walk native spatial buckets in their published
// order; no per-frame global scan, actor cache, reference lease or DLL clock.
int32_t __cdecl AttackMoveFollow(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_FOLLOW_ROUTE || !e->actor.registration || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto found=s.search.routeTypes.find(uint64_t(e->type_index)*4+e->actor.kind);
    if (found==s.search.routeTypes.end() || (!(found->second&1) && !e->data.route.full_control) ||
        !s.followSpace || !s.followSpace->range || !s.ops || !s.ops->tactics) return YR_B_PASS;
    const auto& q=e->data.route;
    if (q.range<=0) return YR_B_PASS;
    const unsigned radius=(unsigned(q.range)+255)/256;
    std::array<YR_SpatialHitV1,512> hits;
    const YR_WorldCellV1 center{q.origin.x/256,q.origin.y/256,0};
    YR_TechnoRefV1 best{};
    double distance=1.e100;
    int bestLayer=3,bestX=INT_MAX,bestY=INT_MAX;
    const auto inspect=[&](const YR_SpatialHitV1& h,int layer) {
        if (h.object.id==e->actor.id || h.object.kind==YR_TECHNO_BUILDING || h.owner!=e->owner.id) return;
        YR_BRoutePressureV1 detail{};
        auto& facts=detail.base;
        auto& a=facts.base.detail.base;
        a.struct_size=sizeof(detail);
        if (s.ops->tactics(&h.object,nullptr,0,-1,&a)!=1 || a.struct_size<sizeof(detail) ||
            !facts.attack_move || (facts.airborne && !(found->second&4)) || a.disabled || a.transported || detail.pressure>=6 ||
            a.owner.id!=e->owner.id || a.owner.generation!=e->owner.generation) return;
        const auto policy=s.search.routeTypes.find(uint64_t(facts.type_index)*4+h.object.kind);
        if (policy!=s.search.routeTypes.end() && (policy->second&1)) return;
        const double dx=double(facts.origin.x)-q.origin.x,dy=double(facts.origin.y)-q.origin.y;
        if (dx*dx+dy*dy>double(q.range)*q.range) return;
        const double gx=double(facts.origin.x)-e->position.x,gy=double(facts.origin.y)-e->position.y,
            gz=double(facts.origin.z)-e->position.z;
        const double d=gx*gx+gy*gy+gz*gz;
        if (d<distance || (d==distance && (layer<bestLayer || (layer==bestLayer &&
            (h.cell.x<bestX || (h.cell.x==bestX && h.cell.y<bestY)))))) {
            distance=d;best=h.object;bestLayer=layer;bestX=h.cell.x;bestY=h.cell.y;
        }
    };
    bool overflow=false,failed=false;
    const bool air=(found->second&4) && s.followSpace->struct_size>=offsetof(YR_SpaceV1,air_range)+sizeof(s.followSpace->air_range) && s.followSpace->air_range;
    const int loX=int((std::max<int64_t>)(0,int64_t(center.x)-radius)),hiX=int((std::min<int64_t>)(511,int64_t(center.x)+radius));
    const int loY=int((std::max<int64_t>)(0,int64_t(center.y)-radius)),hiY=int((std::min<int64_t>)(511,int64_t(center.y)+radius));
    // Partition only the requested disk. Each square is covered by a <=16-cell
    // public range query. Overflow or a missing center/deck subdivides locally;
    // returned cells outside that square are ignored, preserving unique coverage.
    const auto query=[&](auto&& self,int x,int y,int width,int height,int layer)->void {
        const int cx=x+(width-1)/2,cy=y+(height-1)/2;
        const int dx=(std::max)(cx-x,x+width-1-cx),dy=(std::max)(cy-y,y+height-1-cy);
        unsigned r=0;while(r*r<unsigned(dx*dx+dy*dy))++r;
        YR_WorldCellV1 at{cx,cy,layer==1?1:0};
        const int count=layer==2 ? s.followSpace->air_range(e->actor.generation,at,r,hits.data(),unsigned(hits.size())) :
            s.followSpace->range(e->actor.generation,at,r,hits.data(),unsigned(hits.size()));
        if(count>=0 && count<=int(hits.size())) {
            for(int i=0;i<count;++i)if(hits[i].cell.x>=x && hits[i].cell.x<x+width && hits[i].cell.y>=y && hits[i].cell.y<y+height)inspect(hits[i],layer);
            return;
        }
        if(count!=YR_CELL_OVERFLOW && count!=YR_SIM_BAD_ARGUMENT){failed=true;return;}
        if(width==1 && height==1){if(count==YR_CELL_OVERFLOW)overflow=true;return;}
        if(width>=height){const int n=width/2;self(self,x,y,n,height,layer);self(self,x+n,y,width-n,height,layer);}
        else{const int n=height/2;self(self,x,y,width,n,layer);self(self,x,y+n,width,height-n,layer);}
    };
    for(int layer=0;layer<(air?3:2);++layer) {
        // Usual small-radius acquisitions retain the original single-query path.
        const int count=radius<=YR_SPACE_RADIUS ? (layer==2 ? s.followSpace->air_range(e->actor.generation,center,radius,hits.data(),unsigned(hits.size())) :
            s.followSpace->range(e->actor.generation,YR_WorldCellV1{center.x,center.y,layer},radius,hits.data(),unsigned(hits.size()))) : YR_CELL_OVERFLOW;
        if(count>=0 && count<=int(hits.size())) {for(int i=0;i<count;++i)inspect(hits[i],layer);continue;}
        if(count!=YR_CELL_OVERFLOW && count!=YR_SIM_BAD_ARGUMENT){failed=true;break;}
        for(int x=loX;x<=hiX;x+=16)for(int y=loY;y<=hiY;y+=16) {
            const int nx=(std::clamp)(center.x,x,(std::min)(x+15,hiX)),ny=(std::clamp)(center.y,y,(std::min)(y+15,hiY));
            const int64_t dx=int64_t(nx)-center.x,dy=int64_t(ny)-center.y;
            if(dx*dx+dy*dy>int64_t(radius)*radius)continue;
            query(query,x,y,(std::min)(16,hiX-x+1),(std::min)(16,hiY-y+1),layer);
        }
    }
    if(failed)return YR_B_PASS;
    if(overflow) {
        // A single native cell can itself exceed the spatial chain bound. Only
        // this exceptional acquisition uses the existing saved mobile index;
        // ordinary follow ticks never refresh or scan a global actor index.
        if(s.followSpace->struct_size<offsetof(YR_SpaceV1,mobile)+sizeof(s.followSpace->mobile) || !s.followSpace->mobile)return YR_B_PASS;
        YR_MobileSlotV1 slot{sizeof(slot)};
        if(s.followSpace->mobile(e->actor.generation,-1,&slot)!=1 || slot.total<0)return YR_B_PASS;
        const int total=slot.total;
        for(int index=0;index<total;++index){slot={sizeof(slot)};
            if(s.followSpace->mobile(e->actor.generation,index,&slot)!=1)return YR_B_PASS;
            if(!slot.object.registration||slot.owner.id!=e->owner.id)continue;
            const YR_SpatialHitV1 h{slot.object,{slot.x/256,slot.y/256,0},slot.owner.id};inspect(h,slot.object.kind==YR_TECHNO_AIRCRAFT?2:0);
        }
    }
    out->value=best.registration ? 1 : 2;
    out->target=best;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
