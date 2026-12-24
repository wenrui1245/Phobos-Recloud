// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Rules/Body.h defaults and Techno/Hooks.cpp scoring. The shipped
// implementation uses a bonus on kills and the multiplier alone for loss.
void BindBattle(BattleCues& b,const Rules& c,const Rules& global) {
    // shared.read contributes even missing keys to the session binding.
    // Read exactly the same layers whether local listeners exist or not.
    auto factors=[](BattleCues::Values& v,const Rules& in) {
        v.win.veteran=float(in.real("BattleAdvantage.VeteranKillingMultiplier",v.win.veteran,0,1.e6));
        v.win.elite=float(in.real("BattleAdvantage.EliteKillingMultiplier",v.win.elite,0,1.e6));
        v.win.controlled=float(in.real("BattleAdvantage.MindControlledKillingMultiplier",v.win.controlled,0,1.e6));
        v.loss.veteran=float(in.real("BattleAdvantage.VeteranLostMultiplier",v.loss.veteran,0,1.e6));
        v.loss.elite=float(in.real("BattleAdvantage.EliteLostMultiplier",v.loss.elite,0,1.e6));
        v.loss.controlled=float(in.real("BattleAdvantage.MindControlledLostMultiplier",v.loss.controlled,0,1.e6));
    };
    if (!b.bound) {
        b.bound=true;
        b.enabled=global.flag("BattleAdvantage.Enabled",0)!=0;
        if (!b.enabled) return;
        factors(b.base,global);
        auto& r=b.rules;
        auto read=[&](const char* key,float& value){value=float(global.real(key,value,0,1.e12));};
        read("BattleAdvantage.AdvantageMaxValue",r.maxWin);
        read("BattleAdvantage.DisadvantageMaxValue",r.maxLoss);
        read("BattleAdvantage.OverwhelmingMaxValue",r.maxTriumph);
        read("BattleAdvantage.AdvantageDecayRate",r.winDecay);
        read("BattleAdvantage.DisadvantageDecayRate",r.lossDecay);
        read("BattleAdvantage.OverwhelmingDecayRate",r.triumphDecay);
        read("BattleAdvantage.IntensityUpperThreshold",r.high);
        read("BattleAdvantage.IntensityLowerThreshold",r.low);
        read("BattleAdvantage.CasualtyRatioUpperThreshold",r.good);
        read("BattleAdvantage.CasualtyRatioLowerThreshold",r.bad);
        read("BattleAdvantage.OverwhelmingUpperThreshold",r.enter);
        read("BattleAdvantage.OverwhelmingLowerThreshold",r.leave);
    }
    if (!b.enabled) return;
    auto v=b.base;
    factors(v,c);
    v.gain=float(c.real("BattleAdvantage.KillingValue",-1,0,1.e12));
    v.cost=float(c.real("BattleAdvantage.LostValue",-1,0,1.e12));
    v.triumph=float(c.real("BattleAdvantage.OverwhelmingValue",0,0,1.e12));
    if (!b.casualty || !b.cue) return;
    if (!(v==b.base)) b.overrides.insert_or_assign(c.section,v);
    else if (const auto i=b.overrides.find(c.section);i!=b.overrides.end()) b.overrides.erase(i);
}
void BattleMusic(BattleCues& b,const Rules& c) {
    if (!b.enabled) return;
    BattleCues::Music m;
    auto theme=[&](const char* key,char (&out)[32]) {
        int32_t numeric{};
        if (c.text(key,out)!=Result::Applied || !_stricmp(out,"none") || !_stricmp(out,"<none>") ||
            YRpp::Ini::Integer(out,numeric)) out[0]=0;
    };
    theme("Music.Combat",m.combat);theme("Music.Losing",m.losing);theme("Music.Trumpet",m.trumpet);
    if (b.casualty && b.cue && (*m.combat || *m.losing || *m.trumpet)) b.countries.emplace(c.section,m);
}
int32_t __cdecl BattleCue(void* user,const YR_BEventV1* event,YR_BReplyV1* out) noexcept try {
    if (!user || !event || event->struct_size<sizeof(*event) || event->tick<0 ||
        (event->stage!=YR_B_LOCAL_LOSS && event->stage!=YR_B_LOCAL_CUE)) return YR_B_PASS;
    auto& b=static_cast<State*>(user)->battle;
    if (!b.casualty || !b.cue || !b.enabled || b.countries.empty()) return YR_B_PASS;
    const auto& e=*event;
    const bool loss=e.stage==YR_B_LOCAL_LOSS;
    const auto viewer=loss ? e.data.local_loss.viewer:e.owner;
    if (!viewer.generation || unsigned(viewer.slot)>=32 || viewer.id<0) return YR_B_PASS;
    auto& a=b.local;
    if (viewer.generation!=a.viewer.generation || viewer.id!=a.viewer.id ||
        viewer.slot!=a.viewer.slot || e.tick<a.last) {a={};a.viewer=viewer;}
    const auto& r=b.rules;
    if (loss) {
        const auto& x=e.data.local_loss;
        if (!x.details || x.observer || !x.type_name || !*x.type_name || !e.actor.registration ||
            e.actor.generation!=viewer.generation || e.owner.generation!=viewer.generation ||
            unsigned(e.owner.slot)>=32 || e.owner.id<0) return YR_B_PASS;
        const auto& k=*x.details;
        if (k.capture || k.neutral || k.victim.generation!=viewer.generation || k.victim.id<0 ||
            unsigned(k.victim.slot)>=32 || k.victim.id==e.owner.id || unsigned(k.veteran_rank)>2) return YR_B_PASS;
        const bool own=k.victim.id==viewer.id && k.victim.slot==viewer.slot;
        const bool kill=e.owner.id==viewer.id && e.owner.slot==viewer.slot;
        if ((!own && !kill) || (own ? k.victim_allies&(1u<<e.owner.slot):k.killer_allies&(1u<<k.victim.slot)))
            return YR_B_PASS;
        const auto it=b.overrides.find(x.type_name);
        const auto& v=it==b.overrides.end() ? b.base:it->second;
        const auto& f=own ? v.loss:v.win;
        const float factor=(k.veteran_rank==2 ? f.elite:k.veteran_rank==1 ? f.veteran:1.f)*
            (k.mind_controlled ? f.controlled:1.f);
        const float points=float((std::max)(k.points,0));
        if (a.last<0) a.last=e.tick-1;
        if (own) a.loss=(std::min)(r.maxLoss,a.loss+(v.cost>=0 ? v.cost:points)*factor);
        else {
            a.win=(std::min)(r.maxWin,a.win+(v.gain>=0 ? v.gain:points)*(1.f+factor));
            a.triumph=(std::min)(r.maxTriumph,a.triumph+v.triumph);
        }
        return YR_B_PASS;
    }
    if (!out || out->struct_size<sizeof(*out) || e.tick==a.reported) return YR_B_PASS;
    const bool observer=e.data.notice.observer!=0;
    const int delta=a.last<0 ? 1:e.tick-a.last;
    a.last=a.reported=e.tick;
    a.win=(std::max)(0.f,a.win-r.winDecay*delta);
    a.loss=(std::max)(0.f,a.loss-r.lossDecay*delta);
    a.triumph=(std::max)(0.f,a.triumph-r.triumphDecay*delta);
    const auto old=a.phase;
    const float intensity=a.win+a.loss;
    const float ratio=a.loss>0 ? a.win/a.loss : a.win>0 ? std::numeric_limits<float>::infinity():1.f;
    if (observer) {a.win=a.loss=a.triumph=0;a.phase=BattleCues::Normal;}
    else if (a.triumph>r.enter && old!=BattleCues::Triumphal) a.phase=BattleCues::Triumphal;
    else if (old==BattleCues::Triumphal) {
        if (a.triumph<r.leave) {a.phase=BattleCues::Normal;a.win=a.loss=0;}
    } else if (intensity>r.high && old==BattleCues::Normal) a.phase=BattleCues::Combat;
    else if (intensity<r.low) a.phase=BattleCues::Normal;
    else if (intensity>r.high && ratio<r.bad) a.phase=BattleCues::Losing;
    else if (intensity>r.low && ratio>r.good && old==BattleCues::Losing) a.phase=BattleCues::Combat;
    if (old==a.phase) return YR_B_PASS;
    const auto entry=e.data.notice.name ? b.countries.find(e.data.notice.name):b.countries.end();
    const char* name=nullptr;
    if (entry!=b.countries.end()) {
        const auto& m=entry->second;
        if (a.phase==BattleCues::Combat) name=m.combat;
        else if (a.phase==BattleCues::Losing) name=m.losing;
        else if (a.phase==BattleCues::Triumphal) name=m.trumpet;
    }
    if (!name || !*name) {
        if (!a.playing) return YR_B_PASS;
        a.playing=false;out->value=2;out->notice=nullptr;return YR_B_SET;
    }
    b.notice={sizeof(b.notice)};
    strcpy_s(b.notice.theme,name);
    a.playing=true;out->value=1;out->notice=&b.notice;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
