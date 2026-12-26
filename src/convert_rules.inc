// SPDX-License-Identifier: GPL-3.0-or-later
// Mix TypeConvertGroup. Compile ordered matches once per rules session.
// Bucket 0 is an absent source house. 1..3: owner/ally/enemy. 4..5:
// neutral ally/enemy. A neutral can also qualify through its relation.
namespace Conversion {
struct Row {
    int to=-1,mask{};
    std::vector<int> from;
};
int house(std::string_view text) {
    int mask=0;
    for (;;) {
        const auto pos=text.find(',');
        const auto tag=Fold(YRpp::Ini::Trim(text.substr(0,pos)));
        if (tag=="OWNER" || tag=="SELF") mask|=1;
        else if (tag=="ALLY" || tag=="ALLIES") mask|=2;
        else if (tag=="ENEMY" || tag=="ENEMIES") mask|=4;
        else if (tag=="NEUTRAL") mask|=8;
        else if (tag=="TEAM") mask|=3;
        else if (tag=="OTHERS") mask|=6;
        else if (tag=="ALL") mask|=15;
        else if (tag!="NONE") return -1;
        if (pos==text.npos) return mask;
        text.remove_prefix(pos+1);
    }
}
Result read(State& s,const Rules& c,uint32_t layer,const std::string& prefix,int def,Row& row) {
    char name[128]{};
    const auto status=c.text((prefix+".To").c_str(),name,layer,layer);
    if (status!=Result::Applied) return status;
    if (!IndexTypes(s)) return Result::Invalid;
    const auto to=s.byName.find(Fold(name));
    if (to==s.byName.end() || to->second<0) return Result::Invalid;
    row.to=to->second;
    const auto sources=YRpp::Ini::Read<4096>(c.ini,c.section,(prefix+".From").c_str(),layer,layer,
        [&](std::string_view list) {
            for (;;) {
                const auto pos=list.find(',');
                const auto id=YRpp::Ini::Trim(list.substr(0,pos));
                const auto from=s.byName.find(Fold(id));
                if (from==s.byName.end() || from->second<0) return false;
                row.from.push_back(from->second);
                if (pos==list.npos) return true;
                list.remove_prefix(pos+1);
            }
        });
    if (sources==Result::Invalid) return Result::Invalid;
    row.mask=def;
    const auto audience=[&](const char* suffix) {
        return YRpp::Ini::Read<256>(c.ini,c.section,(prefix+suffix).c_str(),layer,layer,
            [&](std::string_view text) {return (row.mask=house(text))>=0;});
    };
    const auto newer=audience(".AffectsHouse");
    if (newer==Result::Invalid || (newer==Result::Missing && audience(".AffectedHouses")==Result::Invalid))
        return Result::Invalid;
    return Result::Applied;
}
bool layer(State& s,const Rules& c,uint32_t source,int def,std::vector<Row>& rows) {
    uint32_t reset=0;
    if (YRpp::Ini::Read<80>(c.ini,c.section,"Convert.ResetValues",source,source,
        [&](std::string_view t) {return YRpp::Ini::Boolean(t,reset);})==Result::Invalid) return false;
    if (reset) rows.clear();
    // MultiflagValueableVector permits holes only within inherited rows.
    for (unsigned i=0;;++i) {
        Row r;
        const auto status=read(s,c,source,"Convert"+std::to_string(i),def,r);
        if (status==Result::Invalid) return false;
        if (status==Result::Missing) {
            if (i>=rows.size()) break;
        } else if (i>=4096) return false;
        else if (i==rows.size()) rows.push_back(std::move(r));
        else rows[i]=std::move(r);
    }
    Row first;
    const auto status=read(s,c,source,"Convert",def,first);
    if (status==Result::Invalid) return false;
    if (status==Result::Applied) {
        if (rows.empty()) rows.push_back(std::move(first));
        else rows.front()=std::move(first);
    }
    return true;
}
uint64_t key(int from,int bucket) {return (uint64_t(uint32_t(from))<<3)|bucket;}
void bind(State& s,const Rules& c,int def,ConversionPlan& p) {
    std::vector<Row> rows;
    if (!layer(s,c,YR_INI_RULES,def,rows) || !layer(s,c,YR_INI_MAP,def,rows)) return;
    // The first applicable row consumes the choice even when the
    // destination is incompatible. A wildcard blocks later exact matches.
    for (const auto& r:rows) {
        if ((r.mask&8) && (r.mask&6)!=6) p.neutral=true;
        constexpr int audience[]={15,1,2,4,10,12};
        for (int b=def==1 ? 1:0;b<6;++b) {
            if ((b && !(audience[b]&r.mask)) || p.bySource.contains(key(-1,b))) continue;
            if (r.from.empty()) {
                p.bySource.emplace(key(-1,b),r.to);
                p.mask|=1<<(r.to%4);
            } else for (const int from:r.from) {
                if (p.bySource.try_emplace(key(from,b),r.to).second && from!=r.to && from%4==r.to%4)
                    p.mask|=1<<(from%4);
            }
        }
    }
}
int choose(const State& s,const ConversionPlan& p,const YR_TechnoRefV1& target,int index,int b) {
    if (!target.registration || !target.generation || target.id<=0 || unsigned(target.kind)>YR_TECHNO_AIRCRAFT ||
        unsigned(index)>INT_MAX/4 || !(p.mask&(1<<target.kind))) return -1;
    const auto& m=p.bySource;
    const auto match=[&](int bucket) {
        auto it=m.find(key(index*4+target.kind,bucket));
        if (it==m.end()) it=m.find(key(-1,bucket));
        return it!=m.end() && it->second%4==target.kind && it->second/4!=index ? it->second/4 : -1;
    };
    const int ordinary=match(b);
    if (!p.neutral || b<2) return ordinary;
    // The host can select passengers, but read_owner may return LIMBO.
    // Resolve the owner only if neutrality could change this exact result.
    const int neutral=match(b+2);
    if (ordinary==neutral) return ordinary;
    YR_OwnerInfoV1 info{};
    if (!s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) ||
        !s.reader->read_owner || s.reader->read_owner(&target,&info)!=YR_TECHNO_OK) return -1;
    return info.flags&YR_OWNER_NEUTRAL_ID ? neutral : ordinary;
}
}
void BindDeliveries(State& s,const Rules& c) {
    s.deliveries.clear();
    SuperPlans::clear(s.supers);
    s.notifications.cues.clear();
    SuperPlans::Catalog catalog;
    if (!s.api->catalog) return;
    // The forward catalog is the only public SW list. One configuration
    // pass, never a scan on launch. No mask means no host candidate walk.
    const int count=s.api->catalog(YR_TYPE_SUPER,-1,nullptr,0);
    for (int i=0;i<count;++i) {
        char id[128]{};
        if (s.api->catalog(YR_TYPE_SUPER,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
        if (s.supers.pick) AirCluster::bind(s.supers,Rules{c.ini,id},i);
        if (s.supers.pulse) {
            int slot{};
            if (YRpp::Ini::Read<80>(c.ini,id,"EMPulse.WeaponIndex",YR_INI_RULES,YR_INI_MAP,
                [&](auto text){return YRpp::Ini::Integer(text,slot);})==Result::Applied)
                s.supers.pulseSlots.emplace(i,slot<0 ? int(YR_B_PULSE_AUTO) : slot>126 ? int(YR_B_PULSE_DENY) : slot);
        }
        if (s.events) BindSuperNotice(s.notifications,Rules{c.ini,id},i,s.notice!=0);
        BindSuperDetonation(s.hitOrders,Rules{c.ini,id},i);
        if (s.supers.plan || s.supers.next || s.supers.eligible) catalog.add(id,i);
        if (!s.delivery) continue;
        try {
            if (s.hitOrders.handler) {
                auto [row,added]=s.hitOrders.supers.try_emplace(Fold(id),i);
                if (!added) row->second=-1;
            }
            if (!s.delivery) continue;
            ConversionPlan p;
            Conversion::bind(s,Rules{c.ini,id},1,p);
            if (p.mask) s.deliveries.emplace(i,std::move(p));
        } catch (...) {s.deliveries.erase(i);}
    }
    catalog.bind(s,c.ini);
}
int32_t __cdecl DeliveryDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (user && e && out && e->struct_size>=sizeof(*e) && out->struct_size>=sizeof(*out) &&
        e->stage==YR_B_DELIVERY && e->kind>=10 && e->kind<=22) {
        const int result=Wreckage::Event(*static_cast<State*>(user),*e,*out);
        if (result!=YR_B_PASS) return result;
    }
    // A delayed wreck can still be registered after its strength reached
    // zero. Persist deliberately rejects it. Drop only that actor's trail
    // before a save, without consuming the delivery decision or its reply.
    if (user && e && e->struct_size>=sizeof(*e) && e->stage==YR_B_DELIVERY &&
        e->kind==10 && e->instance>0 && e->actor.id==e->instance &&
        e->actor.registration && e->actor.generation) {
        auto& book=static_cast<State*>(user)->motionArt;
        const auto it=book.actors.find(e->instance);
        if (it!=book.actors.end() && it->second.ref.generation==e->actor.generation &&
            it->second.ref.registration==e->actor.registration &&
            it->second.ref.kind==e->actor.kind && it->second.tick<=e->tick)
            book.retire(e->instance);
    }
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_DELIVERY || (e->kind!=1 && e->kind!=2) || !e->owner.generation ||
        e->owner.id<0 || e->owner.slot<0 || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.delivery || !s.strikeReady) return YR_B_PASS;
    const auto it=s.deliveries.find(e->type_index);
    if (it==s.deliveries.end()) return YR_B_PASS;
    if (e->kind==1) out->value=it->second.mask;
    else {
        if (e->target.generation!=e->owner.generation) return YR_B_PASS;
        const auto& v=e->data.scene;
        const int to=Conversion::choose(s,it->second,e->target,v.resource,v.flags&4 ? 1 : v.flags&8 ? 2 : 3);
        if (to<0) return YR_B_PASS;
        out->value=to;
    }
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
