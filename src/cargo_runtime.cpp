// SPDX-License-Identifier: GPL-3.0-or-later
#include "cargo_runtime.h"
#include "p11_digits.h"
#include <climits>
#include <cstring>

namespace PhobosCargo {
namespace {
constexpr uint32_t format=0x50440102;
constexpr uint32_t seatLimit=65536;
}
uint64_t Runtime::Hash(const Entry& e) noexcept {
    // Never include runtime generation, registration or allocator order.
    uint64_t h=14695981039346656037ull;
    const auto mix=[&](int n){h=(h^uint32_t(n))*1099511628211ull;};
    mix(e.actor.id);mix(e.actor.kind);mix(e.type);mix(e.timer.remaining);
    return h;
}
void Runtime::Clear() noexcept {
    labels.clear();live.clear();due.clear();seats.clear();word=0;
}
void Runtime::Retire(int id,bool retired) noexcept {
    if (retired) labels.erase(id);
    auto it=live.find(id);
    if (it==live.end()) return;
    word^=Hash(it->second);
    live.erase(it);
}
void Runtime::Store(const Entry& e) {
    auto [it,added]=live.try_emplace(e.actor.id,e);
    if (!added) {word^=Hash(it->second);it->second=e;}
    word^=Hash(e);
}
bool Runtime::ReadSeats(const YR_TechnoRefV1& ref,uint32_t count) {
    if (!count || count>seatLimit) return false;
    if (seats.size()<count) seats.resize(count);
    uint32_t n=0;
    return actions->read_seats(&ref,seats.data(),count,&n)==1 && n==count;
}
void Runtime::Tick(const YR_TechnoRefV1& actor,int type,int frame,int count,bool inhibited) {
    if ((live.empty() && (!count || rules.empty())) || draining || !actions || actor.id<=0 || !actor.generation || !actor.registration ||
        unsigned(actor.kind)>3 || type<0 || frame<0 || count<0) return;
    const auto found=rules.find(Key(actor.kind,type));
    if (found==rules.end()) {Retire(actor.id);return;}
    auto old=live.find(actor.id);
    if (old!=live.end() && (old->second.type!=type || old->second.actor.kind!=actor.kind ||
        old->second.actor.registration!=actor.registration || old->second.actor.generation!=actor.generation)) {
        Retire(actor.id);
        old=live.end();
    }
    const auto& p=found->second;
    if ((inhibited && !p.underEMP) || (old!=live.end() && old->second.last==frame)) return;
    if (!count) {Retire(actor.id);return;}
    if (old==live.end() && live.size()>=limit) return;
    Entry next{actor,type,old==live.end() ? Timer{} : old->second.timer,frame};
    if (p.targets==15 && next.timer.remaining>1 && (count>1 || actor.kind!=YR_TECHNO_UNIT)) {
        // At most one sling per unit. At least one eligible ordinary
        // seat remains, so no snapshot is needed between start and expiry.
        --next.timer.remaining;
        Store(next);
        return;
    }
    // Every seat is eligible with the default mask (except a suspended
    // sling). Restricted filters must recheck the current hold. No pointer
    // to a row survives a transport request or even the current callback.
    if (!ReadSeats(actor,count)) return;
    YR_CargoSettlementV1 req{};
    const auto step=Decide(p,next.timer,actor,{seats.data(),size_t(count)},req);
    if (step==Step::Invalid) return;
    if (step==Step::Ready) {
        if (due.size()>=limit) return;
        due.push_back(actor.id);
        next.timer.remaining=0;
    }
    if (next.timer.remaining<0) Retire(actor.id);
    else Store(next);
}
void Runtime::Commit(uint64_t token,int frame) {
    if (draining || !actions || due.empty()) return;
    draining=true;
    struct Reset { Runtime& r; ~Reset(){r.due.clear();r.draining=false;} } reset{*this};
    // Only this frame's ready carriers, once in native AI order. A previous
    // settlement may have invalidated any later owner or passenger.
    for (int id:due) {
        const auto it=live.find(id);
        if (!token || it==live.end() || it->second.last!=frame || it->second.timer.remaining) continue;
        auto e=it->second;
        const auto policy=rules.find(Key(e.actor.kind,e.type));
        if (policy==rules.end()) {Retire(id);continue;}
        uint32_t count=0;
        if (actions->read_seats(&e.actor,nullptr,0,&count)!=1) continue;
        if (!count) {Retire(id);continue;}
        if (!ReadSeats(e.actor,count)) continue;
        YR_CargoSettlementV1 req{};
        if (Decide(policy->second,e.timer,e.actor,{seats.data(),count},req)!=Step::Ready) {
            if (e.timer.remaining<0) Retire(id);
            continue;
        }
        // On rejection retain the expired timer for a fresh query next
        // frame. A nested retirement may erase it before this call returns.
        int refund=0;
        YR_CargoReceiptV1 receipt{req,&refund};
        receipt.base.request.struct_size=sizeof(receipt);
        // Presentation is recorded only after a successful economic command.
        // Visibility never participates in timer, selection or settlement.
        const auto display=policy->second.display;
        const auto houses=policy->second.displayHouses;
        if (actions->transport(token,&receipt.base.request)==1) {
            Retire(id);
            if (display && houses && refund>0 && labels.size()<limit) try {
                labels.insert_or_assign(id,Label{e.actor,req.request.carrier_owner,e.type,frame,refund,houses});
            } catch (...) {}
        }
    }
}
void Runtime::Draw(const YR_BEventV1& e,const YR_TechnoReaderV1* reader) {
    const auto it=labels.find(e.actor.id);
    if (it==labels.end()) return;
    const auto label=it->second;
    const auto age=int64_t(e.tick)-label.tick;
    if (age<0 || age>75 || e.actor.registration!=label.ref.registration ||
        e.actor.generation!=label.ref.generation || e.actor.kind!=label.ref.kind || e.owner.id!=label.owner) {
        labels.erase(it);return;
    }
    const auto& m=e.data.marker;
    if (!m.render || !m.render->blend || (m.flags&YR_B_MARKER_OBSERVER) || m.strength<=0) return;
    const unsigned relation=(m.flags&YR_B_MARKER_OWN)?1:(m.flags&YR_B_MARKER_ALLY)?2:12;
    if ((label.houses&relation)!=relation || !reader || !reader->read) return;
    YR_TechnoSnapshotV1 live{};
    if (reader->read(&e.actor,label.type,&live)!=YR_TECHNO_OK || live.strength<=0 ||
        live.owner_id!=label.owner || (live.flags&YR_TECHNO_IN_LIMBO)) return;
    PhobosDisplay::Digits digits;
    if (digits.money(label.cash)) digits.paint(*m.render,e.position.x,int64_t(e.position.y)-age,1,0xff00ff00u,false);
}
int Runtime::Save(uint8_t* out,uint32_t n) const noexcept {
    if (!out || n!=bytes || draining || !due.empty() || !modules || !modules->persist) return 0;
    std::memset(out,0,n);
    const uint32_t count=uint32_t(live.size());
    std::memcpy(out,&format,4);std::memcpy(out+4,&count,4);
    out+=8;
    // Exactly the live rows, at save time only. Stable ascending identity.
    for (const auto& [id,e]:live) {
        Record rec{{},e.type,e.timer.remaining};
        if (modules->persist(&e.actor,&rec.ref)!=1 || rec.ref.id!=id || rec.ref.kind!=e.actor.kind) return 0;
        std::memcpy(out,&rec,sizeof(rec));out+=sizeof(rec);
    }
    return 1;
}
int Runtime::Validate(const uint8_t* in,uint32_t n) noexcept {
    if (!in || n!=bytes) return 0;
    uint32_t magic,count;
    std::memcpy(&magic,in,4);std::memcpy(&count,in+4,4);
    if (magic!=format || count>limit) return 0;
    const auto end=in+n;
    in+=8;
    int previous=0;
    // Reject duplicate/out-of-order identities, unknown fields and dirty
    // reserved bytes before any restore action. Fixed at 64 KiB + header.
    for (uint32_t i=0;i<count;++i) {
        Record rec;
        std::memcpy(&rec,in,sizeof(rec));in+=sizeof(rec);
        if (rec.ref.id<=previous || unsigned(rec.ref.kind)>3 || rec.type<0 ||
            rec.type>=INT_MAX/4 || rec.remaining<0) return 0;
        previous=rec.ref.id;
    }
    while (in<end) if (*in++) return 0;
    return 1;
}
int Runtime::Restore(const uint8_t* in,uint32_t n,YR_RebindActorV1 bind) noexcept try {
    Clear();
    if (!bind || !Validate(in,n)) return 0;
    uint32_t count;
    std::memcpy(&count,in+4,4);in+=8;
    // Rebind each saved actor exactly once in the restore window.
    for (uint32_t i=0;i<count;++i) {
        Record rec;
        std::memcpy(&rec,in,sizeof(rec));in+=sizeof(rec);
        Entry e{{},rec.type,{rec.remaining}};
        if (bind(rec.ref,&e.actor)!=1 || !e.actor.registration || !e.actor.generation ||
            rec.ref.id!=e.actor.id || rec.ref.kind!=e.actor.kind) {Clear();return 0;}
        Store(e);
    }
    return 1;
} catch (...) {Clear();return 0;}
}
