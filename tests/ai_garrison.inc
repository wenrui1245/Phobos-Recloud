// SPDX-License-Identifier: GPL-3.0-or-later
{
    using G=PhobosAI::Garrison;
    using Error=G::Error;
    using Start=G::Start;
    using Offer=G::Offer;
    using Order=G::Order;
    struct Patch { const char* key;const char* text; } patch{};
    YR_SidebarConfigV2 ini{"",&patch,[](void* ctx,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        const auto& p=*static_cast<const Patch*>(ctx);
        const char* v="";
        if (layer==YR_INI_MAP && p.key && !strcmp(key,p.key)) v=p.text;
        if (layer==YR_INI_RULES) {
            if (!strcmp(section,"AI") && !strcmp(key,"AI.GarrisonDefense")) v="yes";
            if (!strcmp(section,"FORT") && !strcmp(key,"AI.GarrisonDefense.Plans")) v="Mix, Tank";
            if (!strcmp(section,"Mix")) {
                if (!strcmp(key,"Houses")) v="A,B";
                if (!strcmp(key,"Role")) v="AntiAir,ANTIINFANTRY,antiAir";
                if (!strcmp(key,"Units")) v="E2,FLAKT,E2";
                if (!strcmp(key,"Counts")) v="2,2,1";
            }
            if (!strcmp(section,"Tank")) {
                if (!strcmp(key,"Role")) v="AntiArmor";
                if (!strcmp(key,"Units")) v="HTNK";
                if (!strcmp(key,"Counts")) v="1";
            }
        }
        return std::snprintf(buf,n,"%s",v);
    }};
    G g;
    Check(!g.active(false,false,false,false));
    g.bind({ini,"AI"});
    Check(g.active(false,false,false,false) && !g.active(true,false,false,false) &&
        !g.active(false,true,false,false) && !g.active(false,false,true,false) && !g.active(false,false,false,true));
    G::Options opts{};
    const auto lookup=[](std::string_view id) {return id=="Mix" ? 0 : id=="Tank" ? 1:-1;};
    Check(G::options({ini,"FORT"},lookup,opts)==YRpp::Ini::Result::Applied &&
        opts.size==2 && opts.index[0]==0 && opts.index[1]==1);
    patch={"AI.GarrisonDefense.Plans","Mix,Missing"};
    Check(G::options({ini,"FORT"},lookup,opts)==YRpp::Ini::Result::Invalid && opts.size==2);
    patch={};
    const auto country=[](std::string_view id) {return id=="B" ? 1:id=="A" ? 0:-1;};
    const auto unit=[](std::string_view id,bool tank) {
        if (tank) return id=="HTNK" ? 8:-1;
        return id=="E2" ? 0:id=="FLAKT" ? 128:-1;
    };
    G::Plan roster{},vehicle{};
    const auto compile=[&] {return G::compile({ini,"Mix"},5,false,country,unit,roster);};
    Check(compile()==Error::None && roster.total==5 && roster.size==2 && roster.allowed &&
        roster.entries[0].type==0 && roster.entries[0].count==3 &&
        roster.entries[1].type==128 && roster.entries[1].count==2 && roster.roles==3);
    Check(G::compile({ini,"Tank"},1,true,country,unit,vehicle)==Error::None &&
        vehicle.allowed && vehicle.roles==G::Armor);
    patch={"Counts","2"};Check(G::compile({ini,"Tank"},5,true,country,unit,vehicle)==Error::Capacity);
    Check(compile()==Error::Count);
    patch={"Counts","1,2,-1"};Check(compile()==Error::Count);
    patch={"Counts","0,2,1"};Check(compile()==Error::Count);
    patch={"Counts","2147483647,2,1"};Check(compile()==Error::Count);
    patch={"Counts","3,2,1"};Check(compile()==Error::Capacity);
    patch={"Units","E2,HTNK,E2"};Check(compile()==Error::Unit);
    patch={"Role","AntiAir,other"};Check(compile()==Error::Role);
    patch={"Houses","B,C"};Check(compile()==Error::Country);
    Check(roster.allowed && roster.roles==3 && roster.total==5 && vehicle.total==1);
    patch={"Houses","A"};Check(compile()==Error::None && !roster.allowed);
    G::Choice best;
    G::Need air{2.,1,0},inf{1.,0,-1},armor{0.,0,-1};
    const auto consider=[&](int id,const G::Plan& p,bool done,bool current,bool obtainable) {
        best.consider(id,p,done,current,obtainable,1799,air,inf,armor);
    };
    consider(0,roster,true,true,true);Check(best.index==-1);
    patch={};Check(compile()==Error::None);
    consider(1,vehicle,false,false,true);consider(0,roster,false,false,true);
    Check(best.index==0 && !best.roles && best.score==4. && air.demand(1800)==1.5);
    consider(1,vehicle,true,false,false);Check(best.index==1 && best.roles==4);
    consider(0,roster,false,true,false);Check(best.index==0 && !best.roles);
    Check(g.start(true,true,true,0,0,0)==Start::Allow && g.start(true,true,true,0,1,0)==Start::Defer &&
        g.start(true,true,true,0,0,1)==Start::Defer && g.start(true,true,false,0,0,0)==Start::Defer &&
        g.start(false,true,true,0,0,1)==Start::Native && g.start(true,false,false,0,1,1)==Start::Native);
    patch={"AI.GarrisonDefense.MaxUnready","-2"};g.bind({ini,"AI"});
    Check(g.limit==0 && g.start(true,true,true,0,0,0)==Start::Defer);
    Check(G::stock(-13,7,true,true,true) && !G::stock(14,-7,true,true,true) &&
        !G::stock(INT_MIN,0,true,true,true) && !G::stock(0,0,true,false,true));
    const auto offer=[](int now,bool miner,bool alternate,int funds=100) {
        return G::offer(now,100,true,true,miner,alternate,true,true,true,funds,100);
    };
    Check(offer(249,false,false)==Offer::Native && offer(250,false,false)==Offer::Reserve &&
        offer(250,false,false,99)==Offer::Native && offer(250,true,true)==Offer::Native &&
        offer(250,false,true)==Offer::YieldOrdinary);
    G::Task task{1800,1,true,true,true,true,false,false,false,false,true};
    Check(G::review(task)==Order::Issue);
    task.issued=true;Check(G::review(task)==Order::Release);
    task.ourOrder=true;Check(G::review(task)==Order::Keep);
    ++task.now;Check(G::review(task)==Order::CancelOwn);
    task.sameUnit=false;Check(G::review(task)==Order::Release);
    task.sameUnit=true;--task.now;task.sameTarget=false;Check(G::review(task)==Order::CancelOwn);
    task.arrived=true;Check(G::review(task)==Order::Release);
}
