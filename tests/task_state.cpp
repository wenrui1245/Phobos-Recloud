// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/task_state.h"
#include <cstdlib>
#include <cstdio>
using namespace PhobosTasks;
namespace {
void check(bool ok,const char* why) {
    if (!ok) {std::fprintf(stderr,"FAIL %s\n",why);std::exit(1);}
}
void settings() {
    struct Layer { const char* mode; };
    Layer map{"Observe"};
    YR_SidebarConfigV2 config{"",&map,
        [](void* user,uint32_t layer,const char* section,const char* key,char* dst,uint32_t cap)->int32_t {
            if (std::strcmp(section,"AI")) return 0;
            const char* v=nullptr;
            if (layer==YR_INI_RULES) {
                if (!std::strcmp(key,"AI.System.Mode")) v="AsSiStEd";
                if (!std::strcmp(key,"AI.System.Arbitration")) v="yes";
                if (!std::strcmp(key,"AI.System.ScanBudget")) v="-9";
                if (!std::strcmp(key,"AI.System.Interval")) v="700";
                if (!std::strcmp(key,"AI.System.Arbitration.AgeStep")) v="0";
                if (!std::strcmp(key,"AI.System.Diagnostics")) v="on";
            } else if (layer==YR_INI_MAP && !std::strcmp(key,"AI.System.Mode"))
                v=static_cast<Layer*>(user)->mode;
            return v ? std::snprintf(dst,cap,"%s",v):0;
        },nullptr};
    Settings defaults{};
    check(defaults.mode==Mode::Legacy && !defaults.arbitration() && defaults.scan==12 &&
        defaults.interval==8 && !defaults.trace,"legacy defaults");
    auto s=Settings::Read(config);
    check(s.mode==Mode::Observe && !s.arbitration() && s.diagnostics && !s.trace &&
        s.ageStep==1 && s.scan==3 && s.interval==300,"clamp; observation never arbitrates");
    map.mode="unknown";check(Settings::Read(config).mode==Mode::Legacy,"unknown clears assisted");
    map.mode=nullptr;s=Settings::Read(config);check(s.arbitration(),"rules inherited");
    Slice slice;
    check(!slice.start(s,299,{1,1,1}) && slice.start(s,300,{1,3,0}) &&
        slice.take()==0 && slice.take()==1 && slice.take()==1 && slice.take()<0 &&
        !slice.start(s,300,{3,0,0}),"budget and duplicate frame");
    check(slice.start(s,600,{1,0,1}) && slice.take()==2 && slice.take()==0 &&
        slice.take()<0,"rotate over available indices only");
}
void trace() {
    Trace q{};
    Trace::Event e{111,0,3,7,22,35,36,1,2,0,true};
    for (int i=0;i<128;++i) check(q.push(e,false),"stage capacity");
    check(!q.push(e,false),"terminal headroom");
    for (int i=0;i<64;++i) check(q.push(e,true),"reserved terminal slot");
    check(!q.push(e,true) && q.dropped==2 && q.ended[2]==65,"count after drops");
    Trace::Event out[2]{};
    check(q.flush(38,out)==2 && out[0].sequence==1 && out[1].sequence==2 &&
        out[0].snapshot==35 && out[0].frame==36 && !q.flush(38,out),"two per flush frame");
    check(q.push(e,true) && q.push(e,true),"ring wraps");
    for (int i=0;i<96;++i) check(q.flush(39+i,out)==2,"drain once");
    check(!q.size && out[1].sequence==194 && out[1].reservation==111,"FIFO");
    for (int i=0;i<62;++i) check(q.push(e,true),"lifetime quota");
    check(!q.push(e,true) && q.ended[2]==130,"terminal reason still counted");
}
void reservations() {
    Ledger a;
    check(!a.begin(Source::Expansion,1,true),"off");
    a.reset(Mode::Observe);
    const auto observed=a.begin(Source::Garrison,1,true,0,11,0);
    check(observed && a.reserve(observed,1,17,19) && !a.held(17,false),"observer never vetoes");
    a.reset(Mode::Assisted);
    check(!a.occupancy(11) && !a.begin(Source::Repair,1,false) &&
        !a.begin(Source::Garrison,1,true,0,11,0),"clear, excluded owner and full site");
    const auto slotZero=a.begin(Source::Repair,0,true);
    check(slotZero && a.reserve(slotZero,0,98,0) && !a.begin(Source::Team,-1,true),
        "house slot zero is valid; no-owner sentinel denied");
    a.finish(slotZero);
    const auto first=a.begin(Source::Garrison,1,true,0,11,2);
    const auto second=a.begin(Source::Garrison,1,true,0,11,2);
    check(first && second>first && a.occupancy(11)==2 &&
        !a.begin(Source::Garrison,1,true,0,11,2),"capacity and serial");
    check(a.reserve(first,1,0,33) && a.reserve(second,1,55,0) &&
        !a.reserve(second,1,56,33) && !a.held(56,false) && a.held(55,false),
        "no partial claim on conflict");
    check(!a.reserve(first,2,90,0) && a.held(33,true) &&
        a.reserve(first,1,77,0) && a.reserve(first,1,77,0) &&
        !a.held(33,true) && a.occupancy(11)==2,"factory to product, no duplicate seat");
    const auto child=a.begin(Source::Production,1,true,first);
    check(child && a.get(child)->parent==first && !a.begin(Source::Production,2,true,first) &&
        !a.reserve(child,1,91,0),"scoped production child");
    a.finish(child);
    const auto other=a.begin(Source::Expansion,2,true);
    check(a.reserve(other,2,78,33),"independent claim");
    a.invalidate(77);
    check(!a.get(first) && a.occupancy(11)==1 && !a.held(77,false),"unit invalidation");
    check(a.begin(Source::Garrison,2,true,0,11,2)!=0,"reuse freed seat");
    a.invalidate(11);
    check(!a.occupancy(11) && !a.held(55,false) && a.held(78,false),"retire only target chain");
    a.invalidate(33);a.finish(other);
    check(!a.held(78,false) && !a.held(33,true),"transfer removes former owner");
    a.reset(Mode::Assisted);
    for (unsigned i=0;i<Ledger::limit-Ledger::headroom;++i)
        check(a.begin(Source::Team,1,true)!=0,"observation capacity");
    check(!a.begin(Source::Team,1,true) && a.begin(Source::Repair,1,true),"managed headroom");
    for (unsigned i=1;i<Ledger::headroom;++i)
        check(a.begin(Source::Repair,1,true)!=0,"managed slots");
    check(!a.begin(Source::Repair,1,true) && a.get(1),"reject only new work at absolute limit");
    a.reset(Mode::Legacy);check(!a.get(1),"failed load clears indexes");
}
void finance() {
    Settings s;s.mode=Mode::Assisted;s.arbitrate=true;
    const Wallet wallet{5000,1000,1000,false};
    const Offer fix{Source::Repair,false,false,false,1000,0,0,0};
    const Offer guard{Source::Garrison,false,true,false,1000,0,0,0};
    Winner w;
    check(w.consider(s,wallet,fix) && w.consider(s,wallet,guard) &&
        !w.consider(s,wallet,fix),"higher priority replaces; no second spend");
    auto recovery=Offer{Source::Expansion,true,false,false,2000,1000,0,0};
    check(w.consider(s,wallet,recovery),"exact recovery budget including startup");
    ++recovery.startup;check(!Winner{}.consider(s,wallet,recovery),"startup shortfall");
    auto poor=wallet;poor.fragile=true;
    check(!Winner{}.consider(s,poor,guard),"fragile cash floor");
    auto zero=fix;zero.cost=0;
    check(Winner{}.consider(s,{0,INT64_MAX,INT64_MAX,true},zero) &&
        !Winner{}.consider(s,{0,INT64_MAX,INT64_MAX,true},fix),"free or oversized obligation");
    auto replace=fix;replace.credit=1000;replace.cost=2000;
    check(Winner{}.consider(s,wallet,replace),"replace previous promise");
    ++replace.credit;check(!Winner{}.consider(s,wallet,replace),"invalid credit");
    auto older=fix;older.age=1800;
    Winner next;
    check(next.consider(s,wallet,guard) && next.consider(s,wallet,older) &&
        next.score==700 && next.source==Source::Repair,"bounded age");
    Quota q;
    s.candidates=7;s.submits=1;
    int64_t first=0,second=0,third=0;
    check(!q.claim(s,20) && q.probe(s,20,first) && first==28 && !q.probe(s,20,first) &&
        q.probe(s,20,second) && !q.probe(s,20,third) && third==0 && q.offers==6,
        "three sources per comparison; same-frame cap and producer cooldown");
    check(q.claim(s,20) && !q.claim(s,20),"global submit limit");
    q.rejected(20);
    check(q.claim(s,20) && !q.claim(s,20) && q.factories(s,20,13)==4 &&
        !q.factories(s,20,5) && q.factories(s,21,2)==2,"refund only rejection; sample once");
    check(!q.probe(s,21,first) && q.probe(s,28,first) && !q.probe(s,27,third) &&
        q.probe(s,INT32_MAX,first) && first>INT32_MAX,"cooldown across frames and safe upper bound");
    q.rejected(20);
    s.mode=Mode::Observe;
    check(!q.claim(s,INT32_MAX) && !q.probe(s,INT32_MAX,third),"observe is read only");
    check(!Winner{}.consider(s,wallet,fix),"disabled in observe");
}
}
int main() {
    settings();trace();reservations();finance();
    std::printf("PASS task policies; event=%zu ring=%zu task=%zu (excluding map nodes)\n",
        sizeof(Trace::Event),sizeof(Trace),sizeof(Ledger::Task));
}
