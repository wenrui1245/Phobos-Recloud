// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct AirInputs {const char *jump,*normal,*target;};
    AirInputs current{"-5, 8, 15","0,-45,2"," JET02 "};
    auto layered=cfg;
    layered.context=&current;
    layered.read=[](void* raw,uint32_t layer,const char*,const char* k,char* out,uint32_t size)->int32_t {
        const auto& row=*static_cast<AirInputs*>(raw);
        const auto text=layer==YR_INI_RULES ? (!strcmp(k,"ThisIsAJumpjet") ? "JET01" : "1,2,3") :
            !strcmp(k,"ThisIsAJumpjet") ? row.target : !strcmp(k,"JumpjetExitCoord") ? row.jump : row.normal;
        return std::snprintf(out,size,"%s",text ? text : "");
    };
    auto present=[](void* raw,uint32_t layer,const char*,const char* k)->int32_t {
        const auto& row=*static_cast<AirInputs*>(raw);
        return layer==YR_INI_RULES || (!strcmp(k,"ThisIsAJumpjet") ? row.target :
            !strcmp(k,"JumpjetExitCoord") ? row.jump : row.normal)!=nullptr;
    };
    int xyz[3]{};
    auto configure=[&](int site){return entry->base.configure(&layered,present,"FACT",site,xyz);};
    Verify(configure(1) && xyz[0]==-5 && xyz[1]==8 && xyz[2]==15,"X034 jumpjet offset before ordinary factory exit");
    Verify(configure(0) && !xyz[0] && xyz[1]==-45 && xyz[2]==2,"X034 product ignores building-only offset");
    current.jump="";
    Verify(configure(1) && xyz[1]==-45,"X034 explicitly cleared special offset");
    current.normal="2147483648,2,3";
    Verify(!configure(1) && xyz[1]==-45,"X034 overflow preserves previous triplet");
    current.normal="0,0,0,1";
    Verify(!configure(0) && xyz[1]==-45,"X034 extra component rejects whole input");
    current.normal=nullptr;
    Verify(configure(1) && xyz[0]==1 && xyz[1]==2 && xyz[2]==3,"X034 absent map inherits generic offset");
    auto select=[&]{return plan->proxy(&layered,present,"PLANE",&proxy);};
    Verify(select() && !strcmp(proxy.type,"JET02"),"X034 map replaces proxy");
    current.target="";Verify(select() && !*proxy.type,"X034 explicit empty clears proxy");
    current.target=nullptr;Verify(select() && !strcmp(proxy.type,"JET01"),"X034 omitted proxy inherited");
    char tooLong[129];std::memset(tooLong,'A',128);tooLong[128]=0;current.target=tooLong;
    Verify(!select() && !strcmp(proxy.type,"JET01"),"X034 reject oversized proxy without erasing previous result");
}
