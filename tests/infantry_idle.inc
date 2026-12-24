// SPDX-License-Identifier: GPL-3.0-or-later
{
    static const char* baseRate{};
    static const char* mapRate{};
    YR_SidebarConfigV2 config{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        if (strcmp(section,"Trooper") || strcmp(key,"IdleActionFrequency")) return 0;
        const auto* value=layer==YR_INI_MAP ? mapRate : layer==YR_INI_RULES ? baseRate : nullptr;
        return value ? std::snprintf(buf,n,"%s",value) : 0;
    },nullptr};
    YR_ParameterV1 in{sizeof(in),YR_RATE_IDLE,{19,140,73,YR_TECHNO_INFANTRY},5,2};
    const auto configureRate=[&](const char* rules,const char* map=nullptr) {
        baseRate=rules;mapRate=map;
        module.configure(module.user,&config,YR_TECHNO_INFANTRY,5,"Trooper");
    };
    const auto check=[&](double low=-1,double high=-1) {
        YR_RateV1 r{41,42};
        const auto result=dumpRate(module.user,&in,&r);
        if (low<0) Verify(!result && r.lower_bits==41 && r.upper_bits==42,"F156 leave native bounds");
        else Verify(result==1 && std::bit_cast<double>(r.lower_bits)==low &&
            std::bit_cast<double>(r.upper_bits)==high,"F156 exact range");
    };
    configureRate("0.125");check(56.25,225.);
    configureRate("0.5","120, 9");check(9,120);
    configureRate("4,4");check(4,4);
    configureRate("0");check(0,0);
    configureRate("7,2147483647","x,5");check(7,2147483647.);
    configureRate("1,2,3");check();
    configureRate("-2");check();
    configureRate("NaN");check();
    configureRate("2000000");check();
    configureRate("2.5,3");check();
    configureRate(nullptr,"12,24");check(12,24);
    in.actor.kind=YR_TECHNO_UNIT;check();in.actor.kind=YR_TECHNO_INFANTRY;
    --in.struct_size;check();++in.struct_size;
    ++in.type;check();--in.type;
    configureRate(nullptr);check();
    configureRate("1");check(450,1800);
    module.configure(module.user,nullptr,0,-1,nullptr);check();
}
