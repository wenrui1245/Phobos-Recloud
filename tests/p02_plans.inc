// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct MiningFixture {const char* land;double cap;int block;};
    MiningFixture in{"NoNe",1.25,1};
    auto rules=src;
    rules.context=&in;
    rules.number=[](void* ptr,uint32_t layer,const char*,const char* key,uint32_t kind,int prev)->int {
        const auto& in=*static_cast<const MiningFixture*>(ptr);
        if (layer!=YR_RULE_VALUE) return prev;
        if (kind==YR_PRESENT) return in.land && !strcmp(key,"IsSimpleDeployer.DisallowedLandTypes");
        if (!strcmp(key,"IsSimpleDeployer.ConsiderPathfinding")) return 1;
        if (!strcmp(key,"IsSimpleDeployer.DisallowOnBuildings")) return in.block;
        if (!strcmp(key,"Deploy.NoTiberium")) return in.block;
        return prev;
    };
    rules.text=[](void* ptr,uint32_t layer,const char*,const char* key,char* dest,uint32_t cap)->int {
        const auto value=static_cast<const MiningFixture*>(ptr)->land;
        if (!value || layer!=YR_RULE_VALUE || strcmp(key,"IsSimpleDeployer.DisallowedLandTypes")) return 0;
        std::snprintf(dest,cap,"%s",value);return 1;
    };
    rules.real=[](void* ptr,const char* id,const char* key,double prev)->double {
        if (strcmp(key,"HarvesterDumpAmount")) return prev;
        return !strcmp(id,"General") ? 3.5 : static_cast<MiningFixture*>(ptr)->cap;
    };
    PH_TypePlanV1 bound{sizeof(bound)};
    auto bind=[&] {return plan->type_plan(&rules,"MINER",YR_TECHNO_UNIT,PH_FACT_SIMPLE,&bound)==1;};
    Verify(bind() && (bound.present&PH_PLAN_LAND) && bound.custom_land && !bound.blocked_land &&
        bound.check_path && bound.block_buildings,"F167 explicit none clears locomotor defaults");
    Verify((bound.present&PH_PLAN_DUMP) && bound.dump_limit==1.25f &&
        (bound.present&PH_PLAN_ORE) && bound.empty_hold,"F152 F158 fractional override and ore veto");
    in={"<NONE>",0.,0};
    Verify(bind() && bound.custom_land && (bound.present&PH_PLAN_DUMP) && !bound.dump_limit &&
        !bound.block_buildings && !bound.empty_hold,"F152 explicit zero overrides positive general amount");
    in={nullptr,-1.,1};
    Verify(bind() && (bound.present&PH_PLAN_LAND) && !bound.custom_land && !bound.dump_limit,
        "F167 omission restores native land defaults");
    in={"none,unknown",1e100,0};
    Verify(bind() && !(bound.present&(PH_PLAN_DUMP|PH_PLAN_LAND)) &&
        (bound.present&PH_PLAN_ORE),"F152 F167 invalid groups fail independently");
    in={"water,beach",2.,0};
    Verify(bind() && (bound.present&PH_PLAN_LAND) && bound.custom_land && bound.blocked_land==0x44,
        "F167 water and beach");
    in.land="wEEDs \tclear,Weeds,TuNnEl";
    Verify(bind() && bound.blocked_land==0xc01,"F167 case, delimiters and repeated names");
    in.land="Clear,Road,Water,Rock,Wall,Tiberium,Beach,Rough,Ice,Railroad,Tunnel,Weeds";
    Verify(bind() && bound.blocked_land==0xfff,"F167 twelve published land types");
    in.land="road,rough,Railroad";
    Verify(bind() && bound.blocked_land==0x282,"F167 map list replaces prior mask");
    in.land="Rock,Ice,BadLand";
    Verify(bind() && !(bound.present&PH_PLAN_LAND) && !bound.custom_land && !bound.blocked_land,
        "F167 unknown map name delegates both layers without partial bits");
    in.land="";
    Verify(bind() && !(bound.present&PH_PLAN_LAND),"F167 empty map preserves host rules");
    char cut[513];
    std::memset(cut,' ',sizeof(cut));
    std::memcpy(cut,"rock",4);cut[511]='x';cut[512]=0;in.land=cut;
    Verify(bind() && !(bound.present&PH_PLAN_LAND),"F167 truncation cannot admit a valid prefix");
    in.land="rock";
    Verify(plan->type_plan(&rules,"MINER",YR_TECHNO_UNIT,0,&bound) && !(bound.present&PH_PLAN_LAND),
        "F167 non-simple vehicle excluded");
    static int landReads{};
    landReads=0;
    rules.resolve=[](uint32_t kind,const char* name)->int32_t {
        if (kind!=YR_LAND_ID) return -1;
        ++landReads;
        if (!_stricmp(name,"Clear")) return 0;
        if (!_stricmp(name,"Weeds")) return 11;
        if (!_stricmp(name,"Beach")) return 12;
        return -1;
    };
    in.land="Clear,Weeds";
    Verify(bind() && landReads==2 && (bound.present&PH_PLAN_LAND) && bound.blocked_land==0x801,
        "F167 native resolver accepts zero and last land ID");
    in.land="Clear,Beach";
    Verify(bind() && landReads==4 && !(bound.present&PH_PLAN_LAND) && !bound.blocked_land,
        "F167 native out-of-range ID cancels entire list");
    in.land="Rock";
    Verify(bind() && landReads==5 && !(bound.present&PH_PLAN_LAND),
        "F167 old or refusing resolver delegates to host");
    in.land="NONE";
    Verify(bind() && landReads==5 && bound.custom_land && !bound.blocked_land,
        "F167 explicit reset is not a native land name");
    in.land="rock";
    rules.text=nullptr;
    Verify(bind() && !(bound.present&PH_PLAN_LAND) && bound.dump_limit==2.f,
        "F167 missing text retains host resolver");
    rules.real=nullptr;
    Verify(bind() && !(bound.present&PH_PLAN_DUMP),"F152 missing real reader cannot erase native cap");
    Verify(plan->type_plan(&rules,"I",YR_TECHNO_INFANTRY,PH_FACT_SIMPLE,&bound) &&
        !(bound.present&(PH_PLAN_LAND|PH_PLAN_DUMP|PH_PLAN_ORE)),"F158 no vehicle flags on infantry");
}
