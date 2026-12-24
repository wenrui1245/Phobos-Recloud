// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(repairEntry && naturalEntry,"building entry providers");
    YR_BEventV1 e{sizeof(e)};
    YR_BReplyV1 r{sizeof(r)};
    e.stage=YR_B_NATURAL;
    e.data.plan.preplaced=1;
    Verify(naturalEntry(module.user,&e,&r)==YR_B_SET && !r.value,"imported natural particle suppressed");
    e.data.plan.mode=5;
    Verify(naturalEntry(module.user,&e,&r)==YR_B_SET && !r.value,"also imported in skirmish");
    e.data.plan.preplaced=0;
    Verify(naturalEntry(module.user,&e,&r)==YR_B_PASS,"nested non-import keeps natural particle");
    e.stage=YR_B_REPAIR_ENTRY;
    const auto repair=[&] {return repairEntry(module.user,&e,&r);};
    YR_SidebarConfigV2 custom{"",nullptr,
        [](void*,uint32_t layer,const char* name,const char* key,char* dst,uint32_t cap)->int32_t {
            if (strcmp(name,"Basic") || strcmp(key,"RepairBaseNodes")) return 0;
            return std::snprintf(dst,cap,"%s",layer==YR_INI_MAP ? "yes":"no");
        },nullptr};
    module.configure(module.user,&custom,YR_TECHNO_BUILDING,2,"HQ");
    Verify(repair()==YR_B_PASS,"skirmish repair stays native");
    e.data.plan.mode=0;
    Verify(repair()==YR_B_SET && r.value==1,"map enables base node repair");
    e.current=1;
    Verify(repair()==YR_B_PASS,"prior grant remains untouched");
    e.original=1;e.current=0;
    Verify(repair()==YR_B_PASS,"preserve a prior override of a native grant");
    e.original=0;
    e.data.plan.preplaced=1;
    Verify(repair()==YR_B_PASS,"preserve explicit imported false");
    e.data.plan.repair=1;
    Verify(repair()==YR_B_PASS,"preserve explicit imported true");
    e.data.plan.preplaced=0;e.data.plan.repair=0;
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(repair()==YR_B_PASS,"clear old rule before next map");
    houseRepairKeys=0;
    static bool globalRepair;
    globalRepair=false;
    YR_SidebarConfigV2 localMap{"",&houseRepairKeys,
        [](void*,uint32_t layer,const char* name,const char* key,char* dst,uint32_t cap)->int32_t {
            Verify(!visitingHouseKeys,"no reentry while borrowing map keys");
            if (layer!=YR_INI_MAP) return 0;
            const char* value="";
            if (!strcmp(name,"Houses")) {
                if (!strcmp(key,"B")) value="East Base";
                if (!strcmp(key,"9")) value="Empty";
                if (!strcmp(key,"0")) value="West Base";
                if (!strcmp(key,"truncated")) value="12345678901234567890";
                if (!strcmp(key,"next")) value="Final";
            } else if (!strcmp(key,"RepairBaseNodes")) {
                if (!strcmp(name,"Basic")) value=globalRepair ? "yes":"no";
                if (!strcmp(name,"East Base")) value="no,yes,no";
                if (!strcmp(name,"Empty")) value="yes,no,unknown";
                if (!strcmp(name,"West Base")) value="yes,no";
                if (!strcmp(name,"1234567890123456789")) value="yes,yes,yes";
                if (!strcmp(name,"Final")) value="no,no,yes";
            }
            return std::snprintf(dst,cap,"%s",value);
        }};
    const auto bindHouses=[&] {
        module.configure(module.user,&localMap,YR_TECHNO_UNIT,0,"First");
        module.configure(module.user,&localMap,YR_TECHNO_BUILDING,2,"HQ");
    };
    const auto request=[&](int slot,int difficulty) {
        e.owner={slot,slot+10,77};
        e.data.plan.difficulty=difficulty;
        return repair()==YR_B_SET;
    };
    bindHouses();
    Verify(houseRepairKeys==1 && !request(0,0) && request(0,1) && !request(0,2),
        "map entry order and easy normal hard");
    Verify(!request(1,0) && request(2,0) && !request(2,1) && !request(2,2),
        "invalid override keeps its slot and short list inherits Basic");
    Verify(!request(3,0) && request(4,2) && !request(5,2) && !request(2,-1),
        "oversized and absent sections do not shift other houses");
    e.data.plan.mode=5;Verify(!request(2,0),"campaign only");
    e.data.plan.mode=0;e.data.plan.preplaced=1;
    Verify(!request(2,0),"preplaced map value wins over house override");
    e.data.plan.preplaced=0;
    module.configure(module.user,nullptr,0,-1,nullptr);
    globalRepair=true;
    bindHouses();
    Verify(houseRepairKeys==2 && !request(0,0) && !request(2,1) && request(2,2) &&
        request(1,0) && request(8,0),"explicit local false overrides global true");
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&custom,YR_TECHNO_BUILDING,2,"HQ");
    Verify(request(0,0),"missing Houses on new map clears previous override");
    module.configure(module.user,nullptr,0,-1,nullptr);
}
