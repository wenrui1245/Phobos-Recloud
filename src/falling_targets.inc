// SPDX-License-Identifier: GPL-3.0-or-later
// Ordered set of current parachutes and other descending Foot objects.
// Stable ID edges retain tie order without hashing transient registrations.
namespace Falling {
using Book=State::Descent;
constexpr uint32_t format=0x314C4146; // FAL1
uint64_t Link(int left,int right) noexcept {
    uint64_t v=(uint64_t(uint32_t(left))<<32)|uint32_t(right);
    v=(v^(v>>30))*0xbf58476d1ce4e5b9ull;
    v=(v^(v>>27))*0x94d049bb133111ebull;
    return v^(v>>31);
}
uint64_t Identity(const YR_TechnoRefV1& ref) noexcept {
    return Link(-1-ref.kind,ref.id);
}
bool Valid(const YR_TechnoRefV1& ref) noexcept {
    return ref.generation && ref.registration && ref.id>0 && unsigned(ref.kind)<YR_TECHNO_BUILDING;
}
bool Append(Book& b,YR_TechnoRefV1 ref) {
    if(b.active.size()>=Book::limit || !b.active.emplace(ref.id,Book::Row{ref,b.last,0}).second) return false;
    if(b.last) b.active.find(b.last)->second.next=ref.id;
    else b.first=ref.id;
    b.digest^=Identity(ref)^Link(b.last,ref.id)^Link(ref.id,0)^Link(b.last,0);
    b.last=ref.id;
    return true;
}
void Remove(Book& b,int id,const YR_TechnoRefV1* source=nullptr) noexcept {
    if(!b.first) return;
    const auto it=b.active.find(id);
    if(it==b.active.end()) return;
    const auto& [ref,prev,next]=it->second;
    if(source && (ref.generation!=source->generation || ref.registration!=source->registration ||
        ref.kind!=source->kind)) return;
    if(prev) b.active.find(prev)->second.next=next; else b.first=next;
    if(next) b.active.find(next)->second.prev=prev; else b.last=prev;
    b.digest^=Identity(ref)^Link(prev,id)^Link(id,next)^Link(prev,next);
    b.active.erase(it);
}

int32_t __cdecl Edge(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept try {
    if(!user || !e || e->struct_size<sizeof(*e) || e->stage!=YR_B_DESCENT ||
        unsigned(e->kind)>1 || !Valid(e->actor)) return YR_B_PASS;
    auto& b=static_cast<State*>(user)->descent;
    if(!b.edge || !b.query) return YR_B_PASS;
    if(!e->kind) Remove(b,e->actor.id,&e->actor);
    else if(b.enabled && e->owner.generation==e->actor.generation && e->type_index>=0) {
        const auto it=b.active.find(e->actor.id);
        if(it!=b.active.end()) {
            // Repeated entry (including registration transfer) does not
            // change tie order. The retire event owns actual ID reuse.
            if(it->second.ref.generation==e->actor.generation && it->second.ref.kind==e->actor.kind)
                it->second.ref=e->actor;
        } else Append(b,e->actor);
    }
    return YR_B_PASS;
} catch(...) {return YR_B_PASS;}

int32_t __cdecl Query(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if(!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_FALL_TARGETS || !e->actor.registration || !e->actor.generation ||
        e->actor.id<=0 || unsigned(e->actor.kind)>YR_TECHNO_BUILDING ||
        e->actor.generation!=e->owner.generation || e->data.descent.limit<=0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& b=s.descent;
    if(!b.enabled || !b.query || !b.edge || !b.first || !s.ops || !s.ops->actor) return YR_B_PASS;
    const int range=e->data.descent.range;
    YR_BActorV1 origin{sizeof(origin)};
    if(range>0 && (s.ops->actor(&e->actor,-1,&origin)!=1 || origin.struct_size<sizeof(origin) ||
        origin.strength<=0)) return YR_B_PASS;
    auto& result=b.result;
    result.clear();
    // Only on a native air-only query. Descents can drift or change
    // altitude between edges. The host owns exact 3-D/weapon and bin tests.
    const double end=double(range)+1.;
    for(int id=b.first;id;) {
        const auto& row=b.active.find(id)->second;
        id=row.next;
        if(row.ref.id==e->actor.id || row.ref.generation!=e->actor.generation) continue;
        YR_BActorV1 live{sizeof(live)};
        if(s.ops->actor(&row.ref,-1,&live)!=1 || live.struct_size<sizeof(live) ||
            live.strength<=0 || !live.falling) continue;
        if(range>0) {
            const double x=double(live.position.x)-origin.position.x,y=double(live.position.y)-origin.position.y;
            if(x*x+y*y>=end*end) continue;
        }
        if(result.size()>=unsigned(e->data.descent.limit)) return YR_B_PASS;
        result.push_back(row.ref);
    }
    if(result.empty()) return YR_B_PASS;
    out->value=1;out->count=uint32_t(result.size());out->selection=result.data();
    return YR_B_SET;
} catch(...) {return YR_B_PASS;}

int Save(const State& s,uint8_t* dest) noexcept {
    const auto& b=s.descent;
    const auto count=uint32_t(b.active.size());
    std::memset(dest,0,Book::bytes);
    std::memcpy(dest,&format,4);std::memcpy(dest+4,&count,4);
    auto* cursor=dest+8;
    for(int id=b.first;id;) {
        const auto& row=b.active.find(id)->second;
        YR_SavedActorV1 saved{};
        if(!s.cargo.modules || !s.cargo.modules->persist || s.cargo.modules->persist(&row.ref,&saved)!=1 ||
            saved.id!=id || saved.kind!=row.ref.kind) return 0;
        std::memcpy(cursor,&saved,sizeof(saved));cursor+=sizeof(saved);id=row.next;
    }
    return 1;
}
int Read(const uint8_t* data,bool capable,Book* dst=nullptr,YR_RebindActorV1 bind=nullptr) noexcept try {
    uint32_t version{},count{};
    std::memcpy(&version,data,4);std::memcpy(&count,data+4,4);
    if(version!=format || count>Book::limit || (count && (!capable || (dst && !bind)))) return 0;
    const auto* cursor=data+8;
    std::unordered_set<uint64_t> seen;
    uint64_t generation=0;
    // One ordered rebuild after native references exist. Validation has
    // no live handles and never mutates the current game.
    for(uint32_t i=0;i<count;++i) {
        YR_SavedActorV1 saved{};
        std::memcpy(&saved,cursor,sizeof(saved));cursor+=sizeof(saved);
        if(saved.id<=0 || unsigned(saved.kind)>=YR_TECHNO_BUILDING) return 0;
        if(!dst) {if(!seen.insert(uint32_t(saved.id)).second) return 0;continue;}
        YR_TechnoRefV1 ref{};
        if(bind(saved,&ref)!=1 || !Valid(ref) || ref.id!=saved.id || ref.kind!=saved.kind ||
            (generation && ref.generation!=generation) || !seen.insert(ref.registration).second ||
            !Append(*dst,ref)) return 0;
        generation=ref.generation;
    }
    for(const auto* end=data+Book::bytes;cursor!=end;++cursor) if(*cursor) return 0;
    return 1;
} catch(...) {return 0;}
}
