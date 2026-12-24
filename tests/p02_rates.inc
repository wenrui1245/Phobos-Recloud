// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct RateLayers {const char *load,*dump,*mapLoad,*mapDump;};
    RateLayers row{"715827882","0.0125","715827883","NaN"};
    auto source=cfg;
    source.context=&row;
    source.localize=nullptr;
    source.read=[](void* ctx,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int {
        const auto& v=*static_cast<const RateLayers*>(ctx);
        const char* text="";
        if (!strcmp(section,"MINING") && (layer==YR_INI_RULES || layer==YR_INI_MAP)) {
            const bool map=layer==YR_INI_MAP;
            if (!strcmp(key,"HarvesterLoadRate")) text=map ? v.mapLoad : v.load;
            if (!strcmp(key,"HarvesterDumpRate")) text=map ? v.mapDump : v.dump;
        }
        return std::snprintf(buf,cap,"%s",text);
    };
    auto bind=[&] {module.configure(module.user,&source,YR_TECHNO_UNIT,29,"MINING");};
    auto rate=miner;
    auto load=[&](int expected) {
        rate.parameter=YR_PARAM_HARVEST_RATE;
        int ticks=31;
        const bool ok=query(module.user,&rate,&ticks)==1;
        return expected<0 ? !ok && ticks==31 : ok && ticks==expected;
    };
    auto dump=[&](double expected) {
        rate.parameter=YR_RATE_DUMP;
        YR_RateV1 out{123,456};
        const bool ok=dumpRate(module.user,&rate,&out)==1;
        return expected<0. ? !ok && out.lower_bits==123 && out.upper_bits==456 :
            ok && out.lower_bits==out.upper_bits && std::bit_cast<double>(out.lower_bits)==expected;
    };
    bind();
    Verify(load(INT_MAX/3) && dump(11.25),"F154 F155 invalid map retains safe rules and threefold limit");
    row={"4","0.0125","0","0"};bind();
    Verify(load(0) && dump(0.),"F154 F155 explicit map zero");
    row={"4","0.0125","24","0.0625"};bind();
    Verify(load(24) && dump(56.25),"F154 F155 independent fractional override");
    rate.actor.kind=YR_TECHNO_INFANTRY;
    Verify(load(-1) && dump(-1.),"F154 F155 same index other family");
    rate.actor=miner.actor;--rate.struct_size;
    Verify(load(-1) && dump(-1.),"F154 F155 short query leaves native values intact");
    ++rate.struct_size;
    row={"715827883","3000000","",""};bind();
    Verify(load(-1) && dump(-1.),"F154 F155 overflow after rebind clears both");
    row={"-1","0.5","","-2"};bind();
    Verify(load(-1) && dump(450.),"F154 F155 invalid load does not discard valid dump");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,29,"Wrong");
    Verify(load(-1) && dump(-1.),"F154 F155 missing rules restore native rates");
}
