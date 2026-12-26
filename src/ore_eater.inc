#include "economic_visual_api.h"
// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Foot/Body.cpp:18. Active-frame delay, default origin. The host owns
// map mutation and affordability. Never derive a payment from local vision.
namespace Conversion {int house(std::string_view);}
struct MealStyle {int audience{},x{},y{};};
struct LocalMeal {
    char name[64]{};
    MealStyle style{};
    void clear() noexcept {name[0]=0;}
    MealStyle take(const char* id) noexcept {
        const bool match=id && name[0] && !std::strcmp(name,id);
        clear(); // one configure call, including invalid types and rebinding
        return match ? style : MealStyle{};
    }
    void capture(const YR_SidebarConfigV2* view,const char* id) noexcept try {
        clear();
        if (!view || !view->read || !id || !*id) return;
        const Rules c{*view,id};
        // Only the independent cameo view. Two local lookups for an ordinary type.
        if (c.number("TiberiumEater.TransDelay",-1,INT_MIN,INT_MAX)<0 ||
            c.flag("TiberiumEater.Display",1)!=1) return;
        const auto length=std::strlen(id);
        if (length>=sizeof(name)) return;
        MealStyle next{15};
        if (YRpp::Ini::Read<256>(*view,id,"TiberiumEater.Display.Houses",YR_INI_RULES,YR_INI_MAP,
            [&](auto text){
                const int mask=Conversion::house(text);
                if (mask<0) return false;
                next.audience=mask;
                return true;
            })==Result::Invalid || !next.audience) return;
        YRpp::Ini::Read<96>(*view,id,"TiberiumEater.Display.Offset",YR_INI_RULES,YR_INI_MAP,
            [&](auto text){
                std::array<int32_t,2> xy{};
                if (!YRpp::Ini::Integers(text,xy)) return false;
                next.x=xy[0]; next.y=xy[1]; return true;
            });
        style=next;
        std::memcpy(name,id,length+1);
    } catch (...) {clear();}
};
LocalMeal localMeal;
void BindEater(State& s,const Rules& c,uint64_t key,MealStyle display) {
    s.meals.plans.erase(key);
    const int delay=c.number("TiberiumEater.TransDelay",-1,INT_MIN,INT_MAX);
    if (delay<0) return;
    char cell[128]{};
    int x=0,y=0;
    const auto first=YRpp::Ini::Read<128>(c.ini,c.section,"TiberiumEater.Cell0",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view v){
            const auto sep=v.find(',');
            return sep!=v.npos && YRpp::Ini::Integer(v.substr(0,sep),x) &&
                YRpp::Ini::Integer(v.substr(sep+1),y);
        });
    if (first==Result::Invalid || x || y || c.text("TiberiumEater.Cell1",cell)!=Result::Missing) return;
    const auto amount=c.number("TiberiumEater.AmountPerCell",0,INT_MIN,INT_MAX);
    const auto factor=c.real("TiberiumEater.CashMultiplier",1.,-FLT_MAX,FLT_MAX);
    State::EaterPlan plan{amount>0 ? amount:0,float(factor),
        c.flag("TiberiumEater.UnderEMP",0)==1,delay};
    plan.audience=display.audience; plan.x=display.x; plan.y=display.y;
    plan.animMove=c.flag("TiberiumEater.AnimMove",0)!=0;
    YRpp::Ini::Read<4096>(c.ini,c.section,"TiberiumEater.Anims",YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
        std::vector<std::string> parsed;
        for (;;) {
            const auto end=v.find(',');
            auto name=YRpp::Ini::Trim(v.substr(0,end));
            char id[128]{};
            if (parsed.size()>=256 || !Text::ParseName(name,id)) return false;
            parsed.emplace_back(id);
            if (end==v.npos) break;
            v.remove_prefix(end+1);
        }
        plan.animations.swap(parsed);return true;
    });
    s.meals.plans.emplace(key,std::move(plan));
}
void RecordEater(State& s,const YR_BEventV1& e) {
    auto& m=s.meals;
    if (m.busy || e.actor.id<=0 || e.tick<0) return;
    if (e.data.motion.removed) {
        // A temporary exit may be followed by a new MOTION_PLAN on the same
        // frame. Invalidate the queued entry until the next frame. Only
        // permanent retirement releases the actor ID.
        const auto pending=m.last.find(e.actor.id);
        if (pending!=m.last.end()) pending->second=~e.tick;
        return;
    }
    if (!e.actor.registration || !e.actor.generation || e.owner.generation!=e.actor.generation ||
        e.actor.id!=e.instance || e.type_index<0 || unsigned(e.actor.kind)>=YR_TECHNO_BUILDING ||
        !m.plans.contains(uint64_t(e.type_index)*4+e.actor.kind)) return;
    // AfterLogic can be skipped when the host suspends the batch. Never
    // carry pending work into a different frame, even without a callback.
    if (!m.queue.empty() && m.queue.front().tick!=e.tick) m.queue.clear();
    const auto [it,fresh]=m.last.try_emplace(e.actor.id,-1);
    auto& tick=it->second;
    if (!fresh && (tick==e.tick || tick==~e.tick)) return;
    m.queue.push_back({e.actor,e.owner,e.type_index,e.tick});
    tick=e.tick;
}
// MOTION is a local visual notification. Only the synchronized pose can
// queue economic work. Leave emissions and the reply to other listeners.
int32_t __cdecl OreMotion(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || e->stage!=YR_B_MOTION_PLAN) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (s.quote && !s.meals.plans.empty()) RecordEater(s,*e);
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
int32_t __cdecl OreQuote(void* user,const YR_BEventV1* e,YR_BReplyV1* r) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !r || r->struct_size<sizeof(*r) ||
        e->stage!=YR_B_HARVEST_QUOTE) return YR_B_PASS;
    const auto* io=static_cast<State*>(user)->meals.active;
    if (!io || e->actor.registration!=io->actor.registration || e->actor.id!=io->actor.id ||
        e->actor.generation!=io->actor.generation || e->actor.kind!=io->actor.kind ||
        e->owner.slot!=io->owner.slot || e->owner.id!=io->owner.id || e->owner.generation!=io->owner.generation ||
        e->position.x!=io->x || e->position.y!=io->y || e->type_index!=io->ore) return YR_B_PASS;
    const auto& h=e->data.harvest;
    r->value=2;
    // Mix Foot/Body.cpp uses effective purifiers without the AI-only
    // credit. An older host exposes only its legacy combined count.
    const int purifiers=e->kind==YR_B_HARVEST_REAL ? e->instance : h.purifiers;
    if (purifiers<0 || h.multiplier!=io->multiplier || h.requested!=io->levels || h.available<1 ||
        h.price<=0 || !std::isfinite(h.bonus) || std::abs(h.bonus)>FLT_MAX)
        return YR_B_SET;
    const int count=io->levels>0 ? (std::min)(io->levels,h.available):h.available;
    if (count!=e->original || count>INT_MAX/h.price) return YR_B_SET;
    // Preserve Mix float promotion and round halfway away from zero.
    const float mult=float(io->multiplier)*(1.f+float(purifiers)*float(h.bonus));
    const double cash=std::round(float(count*h.price)*mult);
    if (!(cash>=-INT_MAX && cash<=INT_MAX)) return YR_B_SET;
    r->value=1;r->dx=count;r->dy=int(cash);
    return YR_B_SET;
}
void CollectOre(State& s,uint64_t token,int frame) noexcept {
    auto& m=s.meals;
    if (m.busy || m.queue.empty()) return;
    m.busy=true;
    // Only configured actors observed this tick, in native motion order.
    // Recheck identity after all other units have run; a map walk cannot
    // recover update order. Reuse queue capacity across frames.
    for (const auto& item:m.queue) {
        if (!token || item.tick!=frame) continue;
        const auto pending=m.last.find(item.ref.id);
        if (pending==m.last.end() || pending->second!=frame) continue;
        const auto it=m.plans.find(uint64_t(item.type)*4+item.ref.kind);
        if (it==m.plans.end()) continue;
        YR_TechnoSnapshotV1 live{};
        if (s.reader->read(&item.ref,YR_TECHNO_ANY_TYPE,&live)!=YR_TECHNO_OK ||
            live.type_index!=item.type || live.strength<=0 || (live.flags&YR_TECHNO_IN_LIMBO)) continue;
        YR_BActorStateV1 a{};
        auto& base=a.launcher.base;
        base.struct_size=sizeof(a);
        if (s.ops->actor(&item.ref,-1,&base)!=1 || base.struct_size<sizeof(a) ||
            !a.active || a.limbo || base.strength<=0 || base.owner.id!=item.owner.id ||
            base.owner.slot!=item.owner.slot || base.owner.generation!=item.owner.generation ||
            (!it->second.underEMP && (a.deactivated || a.emp>0))) continue;
        const int delay=it->second.delay;
        if (delay>1) {
            if (!m.clocks.ready(item.ref)) continue;
        } else m.clocks.retire(item.ref.id);
        const auto pos=base.position;
        YR_BSurfaceV1 tile{sizeof(tile)};
        if (pos.x<0 || pos.y<0 || s.ops->surface(item.ref.generation,pos,&tile)!=1 ||
            tile.struct_size<sizeof(tile) || tile.overlay<0) {
            if (delay>1) m.clocks.retire(item.ref.id);
            continue;
        }
        if (delay>1 && !m.clocks.start(item.ref,delay)) continue;
        YR_HarvestArtV1 request{};
        auto& io=request.base;
        io={sizeof(request),item.ref,item.owner,pos.x/256,pos.y/256,0,it->second.amount,it->second.factor};
        // Resolve the bounded configured list once per due transaction.
        // It never depends on local visibility or label preferences.
        int32_t animations[256]{};
        request.move=it->second.animMove;
        request.count=uint32_t(it->second.animations.size());
        for (uint32_t i=0;i<request.count;++i)
            animations[i]=s.ops->asset(item.ref.generation,YR_TYPE_ANIM,it->second.animations[i].c_str(),-1);
        request.animations=animations;
        // Surface exposes an overlay ID, not an ore ordinal. The four
        // native slots are checked only on an occupied overlay. EXPIRED
        // means no debit. Never retry a refusal or a successful transfer.
        int result=YR_SIM_EXPIRED;
        const int audience=it->second.audience;
        m.active=&io;
        for (;io.ore<4;++io.ore) {
            result=s.ops->harvest_cell(token,&io);
            if (result!=YR_SIM_EXPIRED) break;
        }
        m.active=nullptr;
        // Only a committed nonzero posting may create a local label.
        if (result==YR_SIM_SAMPLED && io.taken>0 && io.credits && s.receipts.watching &&
            s.receipts.generation && item.ref.generation==s.receipts.generation &&
            item.ref.registration && audience && m.last.contains(item.ref.id)) {
            try {
                m.labels.insert_or_assign(item.ref.id,State::MealLabel{
                    item.ref.registration,item.owner.id,item.type,item.tick,io.credits});
            } catch (...) {} // Presentation cannot abort the remaining transactions.
        }
        // Reentrant retirement may already have removed the clock. Do
        // not recreate it after returning from a host write.
        if (delay>1 && (result!=YR_SIM_SAMPLED || io.taken<=0))
            m.clocks.retire(item.ref.id);
    }
    m.queue.clear();m.busy=false;
}
