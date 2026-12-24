// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckPassengerRules() {
    using namespace PhobosCargo;
    YR_SidebarConfigV2 ini{"",nullptr,[](void*,uint32_t layer,const char*,const char* key,char* dest,uint32_t cap)->int {
        if (layer!=YR_INI_RULES) return 0;
        const char* value="";
        if (!strcmp(key,"PassengerDeletion.Rate")) value="2";
        if (!strcmp(key,"PassengerDeletion.AllowedHouses")) value="owner, enemy";
        if (!strcmp(key,"PassengerDeletion.DontScore")) value="yes";
        if (!strcmp(key,"PassengerDeletion.Soylent")) value="yes";
        if (!strcmp(key,"PassengerDeletion.SoylentMultiplier")) value="75%";
        return std::snprintf(dest,cap,"%s",value);
    },nullptr};
    Policy rule;
    Verify(Read({ini,"T"},rule) && rule.targets==5 && rule.bySize,"passenger policy defaults");
    Timer timer;
    const YR_TechnoRefV1 carrier{8,1,1,YR_TECHNO_UNIT};
    YR_SeatInfoV1 rows[]={
        {{8,2,2,0},3,3,4,90,1.,0,0},
        {{8,3,3,0},3,5,1,100,1.5,YR_SEAT_PARASITE,0},
        {{8,4,4,0},3,6,2,150,1.,YR_SEAT_ALLIED,0}};
    YR_CargoSettlementV1 result{};
    auto advance=[&] {return Decide(rule,timer,carrier,rows,result);};
    Verify(advance()==Step::Wait && timer.remaining==4,"oldest eligible by rounded size");
    rows[0].flags=YR_SEAT_HOST_EMP;
    Verify(advance()==Step::Wait && timer.remaining==4,"paused under EMP");
    rows[0].flags=0;
    Verify(advance()==Step::Wait && advance()==Step::Wait && advance()==Step::Wait &&
        advance()==Step::Ready && timer.remaining==-1,"one timer per carrier");
    Verify(result.request.member.id==3 && result.request.carrier_owner==3 && result.request.member_owner==5 &&
        result.request.action==YR_CARGO_SETTLE && result.request.struct_size==sizeof(result) &&
        result.suppression_ticks==50 && !result.credit_kill && result.factor==0.75,"parasite and refund");
    rule.byCost=true;
    rule.cap=2;
    Verify(advance()==Step::Wait && timer.remaining==2,"cost capped");
    rows[1].flags=YR_SEAT_SLING;
    Verify(advance()==Step::Wait && advance()==Step::Ready && result.request.member.id==2 &&
        result.factor==0 && !result.suppression_ticks,"recheck actual seats before commit");
    rows[0].member.generation++;
    Verify(advance()==Step::Invalid && timer.remaining==-1,"stale actor");
    timer.remaining=7;
    Verify(Decide(rule,timer,carrier,{},result)==Step::Wait && timer.remaining==-1,"empty transport");
    ini.read=[](void*,uint32_t layer,const char*,const char* key,char* dest,uint32_t cap)->int {
        if (layer!=YR_INI_RULES) return 0;
        const char* v="";
        if (!strcmp(key,"PassengerDeletion.Rate")) v="1";
        if (!strcmp(key,"PassengerDeletion.AllowedHouses")) v="neutral";
        if (!strcmp(key,"PassengerDeletion.SoylentAllowedHouses")) v="ally";
        if (!strcmp(key,"PassengerDeletion.Soylent") || !strcmp(key,"PassengerDeletion.UnderEMP")) v="yes";
        return std::snprintf(dest,cap,"%s",v);
    };
    Verify(Read({ini,"T"},rule) && rule.targets==8 && rule.refunds==2,"N072 independent neutral policy");
    rows[0].member.generation=carrier.generation;
    rows[0].flags=YR_SEAT_RELATION_VALID|YR_SEAT_PASSIVE|YR_SEAT_HOST_EMP;
    rows[2].flags=YR_SEAT_PASSIVE;
    Verify(advance()==Step::Invalid && timer.remaining==-1,"N072 unknown facts cannot consume or skip oldest");
    rows[2].flags=YR_SEAT_RELATION_VALID|YR_SEAT_ALLIED|YR_SEAT_PASSIVE;
    Verify(advance()==Step::Wait && timer.remaining==1 && advance()==Step::Ready &&
        result.request.member.id==4 && result.factor==1.,"N072 allied neutral, EMP override and exact expiry");
    rows[2].flags=YR_SEAT_RELATION_VALID|YR_SEAT_ALLIED;
    Verify(advance()==Step::Wait && timer.remaining==-1,"N072 passive same owner is self only");
    rule.targets=4;
    rule.refunds=8;
    rows[2].flags=YR_SEAT_RELATION_VALID|YR_SEAT_PASSIVE;
    Verify(advance()==Step::Wait && timer.remaining==1,"N072 passive hostile also matches enemy");
    rows[2].flags=0;
    Verify(advance()==Step::Invalid && timer.remaining==1,"N072 unknown refund preserves clock");
    rows[2].flags=YR_SEAT_RELATION_VALID;
    Verify(advance()==Step::Ready && result.factor==0.,"N072 fresh owner facts at settlement");
    struct Layered {
        const char* rate;
        const char* cost;
        const char* mapRate;
        const char* mapCost;
        int lookups{};
    } layers{"7","yes","0",""};
    ini.context=&layers;
    ini.read=[](void* ctx,uint32_t layer,const char*,const char* key,char* dest,uint32_t cap)->int {
        auto& input=*static_cast<Layered*>(ctx);
        const bool map=layer==YR_INI_MAP;
        const char* v="";
        if (!strcmp(key,"PassengerDeletion.Rate")) v=map ? input.mapRate : input.rate;
        else if (!strcmp(key,"PassengerDeletion.UseCostAsRate")) v=map ? input.mapCost : input.cost;
        else if (!map) {
            ++input.lookups;
            if (!strcmp(key,"PassengerDeletion.Soylent")) v="yes";
            if (!strcmp(key,"PassengerDeletion.AllowedHouses")) v="enemy";
        }
        return std::snprintf(dest,cap,"%s",v);
    };
    const auto bind=[&]{return Read({ini,"T"},rule);};
    Verify(!bind() && !layers.lookups,"N072 map Rate=0 clears even inherited cost mode");
    layers.mapCost="bad";
    Verify(!bind(),"N072 only explicit same-layer cost can override reset");
    layers.mapCost="yes";
    Verify(bind() && rule.byCost && !rule.rate && rule.refund && rule.targets==4,
        "N072 same-layer cost retains base modifiers");
    layers={"7","yes","-1","no"};
    Verify(bind() && !rule.byCost && rule.rate==7 && rule.refund,"N072 invalid rate preserves valid rules rate");
    layers={"0","yes","",""};
    Verify(bind() && rule.byCost && !rule.rate,"N072 rules rate zero with explicit cost");
    layers={"0","no","5",""};
    Verify(bind() && rule.rate==5 && !rule.byCost && !rule.refund && rule.targets==15 && !layers.lookups,
        "N072 map-only policy cannot inherit inactive rules modifiers");
    layers={"","","","yes"};
    Verify(bind() && rule.byCost && !rule.refund && !layers.lookups,"N072 enable cost on map only");
    layers={"","","",""};
    Verify(!bind() && !layers.lookups,"N072 inactive carrier reads activation keys only");
}
