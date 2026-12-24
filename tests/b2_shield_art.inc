// SPDX-License-Identifier: GPL-3.0-or-later
{
    int mode=0;
    YR_SidebarConfigV2 artCfg{"",&mode,[](void* ctx,uint32_t layer,const char* id,const char* key,
                                          char* dst,uint32_t cap)->int32_t {
        const int m=*static_cast<int*>(ctx);
        const char* v="";
        if (layer==YR_INI_RULES && !strcmp(id,"Energy") && !strcmp(key,"BreakAnim")) v="A,B, A";
        if (!strcmp(id,"Flash") && !strcmp(key,"Shield.BreakAnim")) {
            if (layer==YR_INI_RULES) v="C";
            else if (!m) v="D,E";
            else if (m==1) v="<none>";
            else if (m==2) return int32_t(cap)-1;
            else {
                const unsigned length=m==3 ? 256 : 257;
                if (cap<2*length) return m==3 ? int32_t(cap)-1 : -1;
                for (unsigned j=0;j<length;++j) {dst[2*j]='Z';dst[2*j+1]=',';}
                dst[2*length-1]=0;return 2*length-1;
            }
        }
        return std::snprintf(dst,cap,"%s",v);
    },nullptr};
    static_assert(sizeof(PH_ShieldArtV1)==72);
    Verify(s->struct_size>=sizeof(PH_ShieldArtV1),"shield art suffix");
    auto art=reinterpret_cast<const PH_ShieldArtV1*>(s)->break_art;
    const char* const* names=nullptr;
    uint32_t n=0;
    int cookie=-1;
    auto load=[&](int m){mode=m;return p->warhead(&artCfg,"Flash",&cookie);};
    Verify(art && s->begin(&artCfg,values) && !load(0) && cookie==-1 &&
        !fracture(PH_SHIELD_PROBE,"Flash",nullptr,nullptr,0),"art alone cannot activate a break");
    Verify(art("FLASH","energy",&names,&n)==1 && n==2 && !strcmp(names[0],"D") && !strcmp(names[1],"E"),
        "warhead art map override");
    Verify(art(nullptr,"Energy",&names,&n)==1 && n==3 && !strcmp(names[0],"A") && !strcmp(names[2],"A"),
        "retain order and duplicates");
    Verify(!load(1) && art("Flash","Energy",&names,&n)==1 && n==3 &&
        !art("Flash","Other",&names,&n),"empty warhead list uses shield");
    Verify(!load(2) && art("Flash","Energy",&names,&n)==1 && n==1 && !strcmp(names[0],"C"),
        "truncated override keeps rules");
    Verify(!load(3) && art("Flash","Energy",&names,&n)==1 && n==256 && !strcmp(names[255],"Z") &&
        !load(4) && art("Flash","Energy",&names,&n)==1 && n==1 && !strcmp(names[0],"C"),"art count boundary");
    Verify(!art("Flash","Unknown",&names,&n) && !art("","Energy",&names,&n) &&
        !art(nullptr,"Energy",nullptr,&n) && !art(nullptr,"Energy",&names,nullptr) && n==1,
        "invalid art replies do not touch output");
    Verify(!s->begin(nullptr,nullptr) && !art("Flash","Energy",&names,&n) && s->begin(&config,values) &&
        !art("Flash","Energy",&names,&n) && p->warhead(&config,"Split",&a),"no stale art on next scenario");
}
