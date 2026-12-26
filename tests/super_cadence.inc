// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 cycle{sizeof(cycle)};
    cycle.stage=YR_B_SUPER_CYCLE;
    cycle.owner={1,60,19};
    YR_BReplyV1 r{sizeof(r)};
    const auto run=[&](int tick) {
        cycle.tick=tick;
        return swCycle(module.user,&cycle,&r)==YR_B_SET ? r.value:-1;
    };
    Verify(swCycle && run(1)==-1,"unconfigured expert evaluation");
    YR_SidebarConfigV2 custom{"",nullptr,
        [](void* ctx,uint32_t layer,const char* name,const char* key,char* dst,uint32_t cap)->int32_t {
            if (strcmp(name,"General") || strcmp(key,"AISuperWeaponDelay")) return 0;
            if (layer==YR_INI_MAP && ctx) return std::snprintf(dst,cap,"%s",static_cast<char*>(ctx));
            return layer==YR_INI_RULES ? std::snprintf(dst,cap,"7"):0;
        },nullptr};
    char delay[]="4";
    custom.context=delay;
    const auto bind=[&]() {
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&custom,YR_TECHNO_UNIT,2,"T");
    };
    bind();
    cycle.data.super_cycle={1,2,1};
    Verify(run(50)==1 && run(50)==0,"starts once before host campaign IQ gate");
    cycle.original=1;
    Verify(run(51)==0,"expert tick cannot bypass the clock");
    auto initial=word(module.user);
    std::vector<uint8_t> saved(module.state_size);
    const auto noActor=[](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t {return 0;};
    Verify(initial && module.save(module.user,saved.data(),module.state_size) &&
        module.validate(module.user,saved.data(),module.state_size) &&
        !module.validate(module.user,saved.data(),Save24::Cadence.begin),"cadence current and previous layout");
    module.clear(module.user);
    Verify(!word(module.user) && module.restore(module.user,saved.data(),module.state_size,noActor) &&
        word(module.user)==initial,"restore saved house timer");
    bind();
    Verify(run(53)==0 && run(54)==1,"type rebind keeps remaining ticks");
    constexpr size_t start=Save24::Cadence.begin;
    saved[start+8+12+4]^=1;
    Verify(!module.restore(module.user,saved.data(),module.state_size,noActor) &&
        !word(module.user),"failed timer rebind clears earlier state");
    saved[start+8+12+4]^=1;
    saved[start]^=1;
    Verify(!module.validate(module.user,saved.data(),module.state_size),"invalid cadence marker");
    Verify(run(55)==1,"no stale timer after failure");
    cycle.owner.slot=2;
    Verify(run(56)==1,"independent house slots");
    cycle.owner.slot=1;cycle.owner.id=61;
    Verify(run(56)==1,"new identity in reused slot");
    cycle.owner.slot=32;
    Verify(run(57)==-1,"invalid slot");
    cycle.owner.slot=1;
    module.clear(module.user);
    delay[0]='0';bind();
    Verify(run(58)==1 && run(59)==1 && !word(module.user),"zero delay does not persist a timer");
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(run(60)==-1,"return to native expert schedule");
}
