// SPDX-License-Identifier: GPL-3.0-or-later
namespace Sequence {
// No ART key enumeration service. Resolve the 42 documented DoType
// pairs once per distinct sequence section, after image redirection.
void ReadTable(SequenceArt::Table& t,const Rules& c,bool global) {
    static constexpr const char* names[]={
        "Ready","Guard","Prone","Walk","FireUp","Down","Crawl","Up","FireProne",
        "Idle1","Idle2","Die1","Die2","Die3","Die4","Die5","Tread","Swim",
        "WetIdle1","WetIdle2","WetDie1","WetDie2","WetAttack","Hover","Fly","Tumble",
        "FireFly","Deploy","Deployed","DeployedFire","DeployedIdle","Undeploy","Cheer",
        "Paradrop","AirDeathStart","AirDeathFalling","AirDeathFinish","Panic","Shovel",
        "Carry","SecondaryFire","SecondaryProne"};
    static_assert(std::size(names)==std::size(SequenceArt::Table{}.rows));
    for (size_t i=0;i<std::size(names);++i) {
        char key[80]{};
        auto& r=t.rows[i];
        sprintf_s(key,global ? "Sequence.%s.DefaultRate" : "%sRate",names[i]);
        r.ticks=global ? c.number(key,-1,0,INT_MAX/8) :
            PhobosVisual::Art{c}.number(key,0,INT_MAX/8,r.ticks);
        sprintf_s(key,global ? "Sequence.%s.DefaultNormalized" : "%sNormalized",names[i]);
        int normalized=-1;
        if (global) normalized=c.flag(key,-1);
        else YRpp::Ini::Read<48>(c.ini,c.section,key,YR_INI_ART,YR_INI_ART,
            [&](auto v){return Text::ParseBool(v,normalized);});
        if (normalized>=0) r.mode=normalized+1;
    }
}
void Bind(State& s,const Rules& c,int kind,int index) noexcept {
    if (kind!=YR_TECHNO_UNIT && kind!=YR_TECHNO_INFANTRY) return;
    auto& a=s.sequences;
    try {
        if (!a.ready) {
            const Rules av{c.ini,"AudioVisual"};
            if (s.sequenceRate) ReadTable(a.defaults,av,true);
            a.walkFirst=av.flag("WalkFrameFirst",1)!=0;
            a.ready=true;
        }
        char image[128]{},seq[128]{};
        const Rules art{c.ini,c.text("Image",image)==Result::Applied ? image : c.section};
        if (kind==YR_TECHNO_UNIT) {
            if (!PhobosVisual::Art{art}.flag("WalkFrameFirst",a.walkFirst) && s.turretFrame) a.independent.insert(index);
            else a.independent.erase(index);
        } else if (s.sequenceRate) {
            a.infantry.erase(index);
            if (art.text("Sequence",seq,YR_INI_ART,YR_INI_ART)!=Result::Applied || !*seq) return;
            auto it=a.shared.find(seq);
            if (it==a.shared.end()) {
                auto table=a.defaults;
                ReadTable(table,Rules{c.ini,seq},false);
                it=a.shared.emplace(seq,table).first;
            }
            a.infantry.emplace(index,&it->second);
        }
    } catch (...) {
        if (kind==YR_TECHNO_UNIT) a.independent.erase(index);
        else a.infantry.erase(index);
    }
}
int32_t __cdecl Event(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        !e->actor.generation || !e->actor.registration || e->type_index<0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& a=s.sequences;
    if (e->stage==YR_B_SEQUENCE_RATE && s.sequenceRate && a.ready && e->actor.kind==YR_TECHNO_INFANTRY &&
        unsigned(e->kind)<42 && e->data.sequence_rate.frames>0) {
        auto it=a.infantry.find(e->type_index);
        auto& r=(it==a.infantry.end() ? a.defaults : *it->second).rows[e->kind];
        if (r.ticks<0 && (!r.mode || unsigned(e->original)>INT_MAX/8)) return YR_B_PASS;
        out->value=r.ticks<0 ? e->original : r.ticks;
        out->dx=r.mode;
        return YR_B_SET;
    }
    if (e->actor.kind!=YR_TECHNO_UNIT || !a.ready ||
        (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
    const auto& p=e->data.scene;
    if (e->stage==YR_B_TURRET_FRAME && s.turretFrame && p.resource>0 && p.layer>=0 &&
        a.independent.contains(e->type_index)) {
        out->value=p.layer%p.resource;
        return YR_B_SET;
    }
    if (e->stage!=YR_B_TURRET_IMAGE || !s.turretImage || unsigned(p.facing)>=32 || !p.type_name ||
        !*p.type_name || !e->owner.generation) return YR_B_PASS;
    // Only a basename, never a path. Lifetime ends at the next callback.
    size_t n=0;
    for (;n<=24 && p.type_name[n];++n) {
        unsigned char ch=p.type_name[n];
        if (!(ch>='0' && ch<='9') && !(ch>='a' && ch<='z') && !(ch>='A' && ch<='Z') &&
            ch!='_' && ch!='-' && ch!='~') return YR_B_PASS;
    }
    if (n>24) return YR_B_PASS;
    memcpy(a.turret,p.type_name,n);
    memcpy(a.turret+n,"tur.shp",8);
    out->value=1;out->shape_file=a.turret;
    return YR_B_SET;
}
}
