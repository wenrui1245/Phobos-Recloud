// SPDX-License-Identifier: GPL-3.0-or-later
// Distance = max(|x|,|y|)+floor(min(|x|,|y|)/2). Within a ring,
// the legacy enumerator orders by y then x. Emit the difference between
// successive row spans, never rescan the interior. All radii share prefixes.
uint32_t SowOffsets(State& s,int radius) {
    if (s.sowCounts.empty()) {
        s.sowCells.push_back({0,0,0});
        s.sowCounts.push_back(1);
    }
    const auto edge=[](int r,int y) {return (std::min)(r-y/2,2*(r-y)+1);};
    for (int r=int(s.sowCounts.size());r<=radius;++r) {
        for (int y=-r;y<=r;++y) {
            const int ay=std::abs(y),outer=edge(r,ay),inner=ay==r ? -1 : edge(r-1,ay);
            for (int x=-outer;x< -inner;++x) s.sowCells.push_back({x,y,0});
            for (int x=(std::max)(1,inner+1);x<=outer;++x) s.sowCells.push_back({x,y,0});
        }
        s.sowCounts.push_back(uint32_t(s.sowCells.size()));
    }
    return s.sowCounts[radius];
}
void BindSowing(State& s,const YR_SidebarConfigV2& cfg) {
    s.sowReady=true;
    // Use the finalized name table after duplicate rejection. A second
    // catalog read would also have to resolve duplicate and missing slots.
    if (!TerrainNames(s,cfg)) return;
    std::unordered_map<std::string,int> particles;
    bool indexed=false;
    // The public catalog is forward-only. Bind producer rows once, and
    // build a particle name index only if an effect is explicitly requested.
    for (const auto& [name,slot]:s.terrainNames) {
        if (slot<0) continue;
        const Rules c{cfg,name.c_str()};
        if (c.flag("SpawnsTiberium",0)!=1) continue;
        State::Producer p{};
        auto& plan=p.plan;
        plan.struct_size=sizeof(plan);
        plan.particle=-1;
        const auto number=[&](const char* key,int& out,int hi) {
            return YRpp::Ini::Read<48>(cfg,name.c_str(),key,YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view text) {
                    int32_t n{};
                    if (!YRpp::Ini::Integer(text,n) || n<0 || n>hi) return false;
                    out=n;return true;
                })!=YRpp::Ini::Result::Invalid;
        };
        const auto bounds=[&](const char* key,int fallback,int limit,int& lo,int& hi) {
            lo=hi=fallback;
            return YRpp::Ini::Read<64>(cfg,name.c_str(),key,YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view text) {
                    std::array<int32_t,2> v{};
                    if (YRpp::Ini::Integer(text,v[0])) v[1]=v[0];
                    else if (!YRpp::Ini::Integers(text,v)) return false;
                    // A reversed pair is the first value, with no RNG call.
                    if (v[0]<0 || v[0]>limit || v[1]>limit) return false;
                    lo=v[0];hi=(std::max)(lo,v[1]);return true;
                })!=YRpp::Ini::Result::Invalid;
        };
        int radius=1;
        if (!number("SpawnsTiberium.Type",plan.resource,65535) ||
            !number("SpawnsTiberium.Range",radius,256) ||
            !bounds("SpawnsTiberium.GrowthStage",3,255,plan.min_stage,plan.max_stage) ||
            !bounds("SpawnsTiberium.CellsPerAnim",1,262144,plan.min_cells,plan.max_cells)) continue;
        // The row span is 2*min(r-y/2,2*(r-y)+1)+1. Summing both
        // halves gives 1+4*(r+ceil(2*r*r/3)), with 0<=r<=256.
        // Reject over-budget producers before growing the shared prefix.
        const auto r=uint32_t(radius);
        const auto cells=1u+4u*(r+(2u*r*r+2u)/3u);
        if (uint64_t(plan.max_cells)*cells>1048576) continue;
        plan.count=SowOffsets(s,radius);
        if (YRpp::Ini::Read<128>(cfg,name.c_str(),"SpawnsTiberium.Particle",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view text) {
                if (!indexed) {
                    indexed=true;
                    const int n=s.api->catalog(YR_TYPE_PARTICLE,-1,nullptr,0);
                    if (n<0 || n>65536) return false;
                    for (int i=0;i<n;++i) {
                        char id[128]{};
                        if (s.api->catalog(YR_TYPE_PARTICLE,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
                        auto [it,ok]=particles.emplace(Fold(id),i);
                        if (!ok) it->second=-1;
                    }
                }
                const auto it=particles.find(Fold(text));
                if (it==particles.end() || it->second<0) return false;
                plan.particle=it->second;return true;
            })==YRpp::Ini::Result::Invalid) continue;
        p.length=c.number("AnimationLength",0,1,32767);
        p.divisor=c.flag("HasDamagedFrames",0)==1 ? 4 : 2;
        s.producers.emplace(slot,p);
    }
}
int32_t __cdecl SowDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->kind!=YR_B_GROUND || e->type_index<0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    const auto it=s.producers.find(e->type_index);
    if (it==s.producers.end()) return YR_B_PASS;
    const auto& p=it->second;
    if (e->stage==YR_B_TERRAIN_CYCLE && s.sow && s.ground.cycle && e->data.scene.flags==1) {
        const int frames=e->data.scene.frame;
        const int stages=p.length ? p.length : frames/p.divisor;
        if (stages<=0 || stages>frames/2) return YR_B_PASS;
        out->value=stages;
        return YR_B_SET;
    }
    if (e->stage!=YR_B_SOW || !s.sow || p.plan.count>s.sowCells.size() ||
        p.plan.resource>=e->data.scene.resource) return YR_B_PASS;
    // Borrowed until the next call. Avoid a second binding pass just to
    // patch up pointers after the shared prefix buffer stops growing.
    s.currentSow=p.plan;
    s.currentSow.offsets=s.sowCells.data();
    out->sow=&s.currentSow;
    out->value=1;
    return YR_B_STOP;
}
