// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(parallelLine,"AI production watcher");
    YR_SidebarConfigV2 opts{"",nullptr,
        [](void* ctx,uint32_t layer,const char* id,const char* key,char* dst,uint32_t cap)->int32_t {
            const bool global=!strcmp(id,"GlobalControls");
            if (layer==YR_INI_MAP && global && !strcmp(key,"ForbidParallelAIQueues.Vehicle"))
                return snprintf(dst,cap,"no");
            if (layer!=YR_INI_RULES) return 0;
            if (global && ctx && !strcmp(key,"AllowParallelAIQueues")) return snprintf(dst,cap,"no");
            if ((global && (!strcmp(key,"ForbidParallelAIQueues.Vehicle") ||
                !strcmp(key,"ForbidParallelAIQueues.Navy") || !strcmp(key,"ForbidParallelAIQueues.Infantry")
                || !strcmp(key,"ForbidParallelAIQueues.Building"))) ||
                (!strcmp(id,"Jet") && !strcmp(key,"ForbidParallelAIQueues"))) return snprintf(dst,cap,"yes");
            return 0;
        },nullptr};
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_PARALLEL_LINE;e.actor.registration=7;
    auto& p=e.data.plan;
    e.kind=p.kind=YR_TECHNO_UNIT;p.candidate=9;
    auto run=[&](){
        YR_BReplyV1 out{sizeof(out)};
        return parallelLine(module.user,&e,&out)==YR_B_SET ? out.value:-1;
    };
    const auto reset=[&](){module.configure(module.user,nullptr,0,-1,nullptr);};
    reset();
    Verify(run()==-1,"unbound queues");
    module.configure(module.user,&opts,YR_TECHNO_UNIT,8,"Jet");
    Verify(run()==2,"map overrides vehicle ban, track first producer");
    p.reserved=1;p.quantity=1;
    Verify(run()==1,"busy naval line");
    p.reserved=0;e.kind=YR_TECHNO_AIRCRAFT;p.candidate=8;
    Verify(run()==1,"airport final unit ban");
    p.kind=YR_TECHNO_AIRCRAFT;
    Verify(run()==2,"same index distinct final product");
    e.kind=p.kind=YR_TECHNO_BUILDING;
    Verify(run()==1,"building lane");
    e.kind=p.kind=YR_TECHNO_INFANTRY;
    Verify(run()==1,"infantry lane");
    p.candidate=-1;
    Verify(run()==-1,"invalid product");
    e.kind=p.kind=YR_TECHNO_UNIT;p.candidate=8;
    module.configure(module.user,&opts,YR_TECHNO_UNIT,8,"Plain");
    Verify(run()==-1,"rebind removes product ban");
    reset();opts.context=&e;
    module.configure(module.user,&opts,YR_TECHNO_UNIT,8,"Jet");
    Verify(run()==-1 && !word(module.user),"native single queue and no draw");
    reset();
}
