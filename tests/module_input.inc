// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckModuleInput() {
    using In=PhobosSimulation::ModuleInput;
    static int sent,executed,result;
    static uint32_t capacity;
    static YR_ModuleSyncV1 sync{sizeof(sync),
        [](const YR_SyncOptionsV1*)->int32_t {return 1;},
        [](uint32_t id,const uint8_t* data,uint32_t size)->int32_t {
            Verify(id==2 && !size && !data,"house input payload");
            ++sent;return result;
        },
        [](uint32_t id,const uint8_t* data,uint32_t size)->int32_t {
            if (id==In::Aggressive || id==In::CeaseFire) {
                int32_t value=-1;
                if (data && size==sizeof(value)) std::memcpy(&value,data,sizeof(value));
                Verify(value==1,"selection stance carries a validated set value");
            } else Verify((id==In::ManualReload || id==In::Reversing) && !size && !data,"selection input payload");
            ++sent;return result;
        }};
    YR_ServicesV1 registry{sizeof(registry),1,nullptr,nullptr,
        [](void*,const char* id,uint32_t v,uint32_t bytes)->const void* {
            return v==1 && !strcmp(id,YR_MODULE_SYNC_SERVICE) && bytes<=capacity ? &sync : nullptr;
        }};
    const In::Routes routes{0xffffffffu,
        [](void*,const YR_SyncInputV1& e) noexcept {return In::Command(e.key);},
        [](void*,uint64_t token,In::Command c,const YR_SyncNoticeV1& event) noexcept {
            Verify(token==41 && event.base.event==c,"simulation execution");
            ++executed;
        }};
    In policy{};
    sent=executed=0;result=YR_SIM_QUEUED;
    YR_SyncInputV1 in{sizeof(in),In::AutoRepair,0,7,0,11};
    const auto post=[&]{return policy.post(&policy,&in);};
    capacity=sizeof(sync);
    policy.bind(&registry,sync,{routes.enabled,routes.key,nullptr});
    Verify(!policy.routes.enabled && !post(),"no executor, zero wire mask");
    policy.bind(&registry,sync,routes);
    Verify(policy.routes.enabled==0x3e && post() && sent==1,"one queued house command");
    result=1;Verify(!post() && sent==2,"house requires queued status");
    in.key=In::Approach;Verify(!post(),"target required");
    in.key=In::SecondRally;Verify(!post(),"no synthetic target");
    in.key=0xffffffff;Verify(!post() && sent==2,"unknown command");
    in.key=In::ManualReload;result=3;Verify(post() && sent==3,"one host selection request");
    result=0;Verify(!post() && sent==4,"empty selection");
    result=YR_SIM_QUEUE_FULL;Verify(!post() && sent==5,"full, no retry");
    --in.struct_size;Verify(!post() && sent==5,"short local input");++in.struct_size;
    YR_SyncNoticeV1 n{{sizeof(n),In::ManualReload,9,0,nullptr},0,11,1,8,{7,32,41,YR_TECHNO_UNIT}};
    auto run=[&]{return policy.dispatch(&policy,41,&n.base);};
    Verify(run() && executed==1,"validated actor");
    --n.base.struct_size;Verify(!run(),"short selection");++n.base.struct_size;
    n.source_slot=-1;Verify(!run(),"module FIFO refused");n.source_slot=0;
    n.source_id=0;Verify(!run(),"bad sender");n.source_id=11;
    n.sequence=0;Verify(!run(),"invalid sequence");n.sequence=2;
    n.accepted_frame=10;Verify(!run(),"future event");n.accepted_frame=8;
    n.base.size=1;Verify(!run(),"unexpected bytes");n.base.size=0;
    n.selected.registration=0;Verify(!run(),"retired actor");n.selected.registration=32;
    n.base.event=In::AutoRepair;Verify(!run(),"house event with actor");
    n.selected={};Verify(run() && executed==2,"execute without posting again");
    n.base.event=In::Reversing;Verify(!run() && sent==5,"no selection");
    n.base.event=0;Verify(!run(),"frame notice");
    capacity=offsetof(YR_ModuleSyncV1,submit_selection);
    policy.bind(&registry,sync,routes);
    Verify(policy.routes.enabled==2 && !post(),"registry hides optional tail");
    sync.struct_size=capacity;capacity=sizeof(sync);
    policy.bind(&registry,sync,routes);
    Verify(policy.routes.enabled==2 && !post(),"short sync struct");
    sync.struct_size=sizeof(sync);
    const auto saved=sync.submit_selection;sync.submit_selection=nullptr;
    policy.bind(&registry,sync,routes);
    Verify(policy.routes.enabled==2 && !post(),"missing selection slot");
    sync.submit_selection=saved;
    policy.bind(nullptr,sync,routes);
    Verify(!policy.api && !post() && sent==5 && executed==2,"disconnected routes");
    policy.bind(&registry,sync,{In::Bit(In::Aggressive),routes.key,routes.execute});
    in.key=In::Aggressive;result=1;
    Verify(!post() && sent==5,"stance command without a selection resolver");
    policy.stanceSelection=[](int32_t stance)->int32_t {return stance==1 ? 1:-1;};
    Verify(post() && sent==6,"explicit rebind");
    in.key=In::AutoRepair;Verify(!post() && sent==6,"whitelist only");
}
