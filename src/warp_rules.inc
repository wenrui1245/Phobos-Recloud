// SPDX-License-Identifier: GPL-3.0-or-later
// Mix TechnoType/Hooks.Teleport and Techno/Hooks.Transport. No borrowed
// weapon or animation pointers and no sampling during the selection pass.
void BindWarp(State& s,const Rules& c,const Rules& g,uint64_t key) {
    WarpPlan p;
    p.trigger=c.flag("ChronoTrigger",-1);
    const int factor=c.number("ChronoDistanceFactor",INT_MIN,INT_MIN+1,INT_MAX);
    if (factor!=INT_MIN) p.factor=std::max(1,factor);
    p.minimum=c.number("ChronoMinimumDelay",-1,0,INT_MAX);
    p.threshold=c.number("ChronoRangeMinimum",-1,0,INT_MAX);
    p.clear=c.number("ChronoDelay",-1,0,INT_MAX);
    p.pre=c.number("ChronoSpherePreDelay",g.number("ChronoSpherePreDelay",-1,0,INT_MAX),0,INT_MAX);
    p.post=c.number("ChronoSphereDelay",g.number("ChronoSphereDelay",-1,0,INT_MAX),0,INT_MAX);
    p.lock=c.flag("KeepWarping",0)!=0;
    p.keep=c.number("KeepWarping.Distance",-1,0,INT_MAX);
    p.carrier=c.number("OpenTopped.WarpDistance",-1,0,INT_MAX);
    bool effects=false;
    if (s.warpBound) {
        const auto weapon=[&](const char* field,int fallback) {
            char name[128]{};
            if (c.text(field,name)!=Result::Applied) return fallback;
            const auto it=s.warpWeapons.find(name);
            return it!=s.warpWeapons.end() && it->second>=0 ? it->second:fallback;
        };
        p.out=weapon("WarpOutWeapon",-1);
        p.in=weapon("WarpInWeapon",-1);
        p.nearby=weapon("WarpInMinRangeWeapon",p.in);
        p.cells=c.flag("WarpInWeapon.UseDistanceAsDamage",0)!=0;
        effects=p.out>=0 || p.in>=0 || p.nearby>=0;
        const auto list=[&](unsigned stage,const char* field) {
            // Resolve each explicit list only at binding time. Keep duplicates
            // so a single host ticket indexes the exact original sequence.
            YRpp::Ini::Read<4096>(c.ini,c.section,field,YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view text) {
                    if (!IndexAnims(s,c.ini)) return false;
                    std::vector<int> layer;
                    for (;;) {
                        const auto pos=text.find(',');
                        const auto it=s.animNames.find(Fold(YRpp::Ini::Trim(text.substr(0,pos))));
                        if (it==s.animNames.end() || it->second<0) return false;
                        layer.push_back(it->second);
                        if (pos==text.npos) break;
                        text.remove_prefix(pos+1);
                    }
                    p.animation[stage-1].swap(layer);effects=true;
                    return true;
                });
        };
        list(YR_WARP_OUT,"WarpOut");list(YR_WARP_IN,"WarpIn");
        list(YR_SHIFT_OUT,"Chronoshift.WarpOut");list(YR_SHIFT_IN,"Chronoshift.WarpIn");
        list(YR_WARP_AWAY,"WarpAway");
    }
    if (effects || p.lock || p.carrier>=0 || p.trigger>=0 || p.factor>=0 || p.minimum>=0 ||
        p.threshold>=0 || p.clear>=0 || p.pre>=0 || p.post>=0) s.warps.insert_or_assign(key,std::move(p));
    else s.warps.erase(key);
}
int32_t __cdecl WarpEffect(void* user,const YR_WarpStageV1* q,YR_WarpEffectV1* out) noexcept {
    if (!user || !q || q->struct_size<sizeof(*q) || !out || out->struct_size<sizeof(*out) ||
        q->stage<YR_WARP_OUT || q->stage>YR_WARP_AWAY || q->type<0 || !q->actor.registration ||
        !q->actor.generation || q->actor.id<=0 || q->frame<0 || unsigned(q->actor.kind)>YR_TECHNO_BUILDING ||
        q->choice< -1 || q->distance<0 || q->threshold<0) return 0;
    const auto& s=*static_cast<const State*>(user);
    const auto it=s.warps.find(uint64_t(q->type)*4+q->actor.kind);
    if (!s.warpBound || it==s.warps.end()) return 0;
    const auto& p=it->second;
    unsigned stage=q->stage;
    if ((stage==YR_SHIFT_OUT || stage==YR_SHIFT_IN) && p.animation[stage-1].empty()) stage-=2;
    const auto& anim=p.animation[stage-1];
    YR_WarpEffectV1 reply{sizeof(reply),0,-1,-1,0};
    if (q->stage==YR_WARP_OUT) reply.weapon=p.out;
    else if (q->stage==YR_WARP_IN) {
        reply.weapon=q->distance<q->threshold ? p.nearby:p.in;
        if (reply.weapon>=0 && p.cells) reply.flags=YR_WARP_DAMAGE_CELLS;
    }
    if (q->choice>=0) {
        if (anim.size()<2 || unsigned(q->choice)>=anim.size() || out->choices!=anim.size() ||
            out->weapon!=reply.weapon || out->flags!=reply.flags) return 0;
        out->animation=anim[q->choice];
        return 1;
    }
    if (anim.size()>1) reply.choices=uint32_t(anim.size());
    else if (!anim.empty()) reply.animation=anim.front();
    else if (reply.weapon<0) return 0;
    *out=reply;return 1;
}
