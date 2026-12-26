// SPDX-License-Identifier: GPL-3.0-or-later
namespace Model {
using Row=Models::Row;
// Only supplied lists are tokenized, once at type configuration.
// The original catalog has no inverse map, so reuse IndexTypes.
template<class T,class Parse>
bool list(const Rules& c,const char* key,uint32_t first,uint32_t last,std::vector<T>& values,Parse parse,Result* status=nullptr) {
    const auto result=YRpp::Ini::Read<4096>(c.ini,c.section,key,first,last,[&](std::string_view text) {
        std::vector<T> tmp;
        for (;;) {
            const auto sep=text.find(',');
            const auto item=YRpp::Ini::Trim(text.substr(0,sep));
            T n{};
            if (item.empty() || tmp.size()>=256 || !parse(item,n)) return false;
            tmp.push_back(n);
            if (sep==text.npos) break;
            text.remove_prefix(sep+1);
        }
        values.swap(tmp);return true;
    });
    if (status) *status=result;
    return result==Result::Applied;
}
void images(State& state,const Rules& c,int kind,Row& r) {
    if (kind!=YR_TECHNO_UNIT && kind!=YR_TECHNO_AIRCRAFT) return;
    auto type=[&](std::string_view v,int& n) {
        if (!IndexTypes(state)) return false;
        const auto it=state.byName.find(Fold(v));
        if (it==state.byName.end() || it->second<0 || it->second%4!=kind) return false;
        n=it->second/4+1;return true;
    };
    auto named=[&](const char* key) {
        int n=0;
        YRpp::Ini::Read<128>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](auto v){return type(v,n);});
        return n;
    };
    char mode[32]{};
    const auto read=c.text("Image.Condition",mode);
    if (read==Result::Invalid) return;
    if (!*mode || !_stricmp(mode,"Health")) {
        r.yellow=named("Image.ConditionYellow");r.red=named("Image.ConditionRed");
        if (kind==YR_TECHNO_UNIT) {
            r.waterYellow=named("WaterImage.ConditionYellow");r.waterRed=named("WaterImage.ConditionRed");
        }
        return;
    }
    const int select=!_stricmp(mode,"Ammo") ? 1 : !_stricmp(mode,"Passengers") ? 2 :
        !_stricmp(mode,"Storage") ? 3 : !_stricmp(mode,"Rank") ? 4 : !_stricmp(mode,"AttachEffect") ? 5 : 0;
    if (!select) return;
    if (!list(c,"Image.Types",YR_INI_RULES,YR_INI_MAP,r.types,type)) return;
    if (select==5) {
        std::vector<std::string> effects;
        if (!list(c,"Image.AttachEffects",YR_INI_RULES,YR_INI_MAP,effects,[](auto v,std::string& name) {
            char id[64]{};
            if (!Text::ParseName(v,id)) return false;
            name=Fold(id);return true;
        }) || effects.size()!=r.types.size()) return;
        for (size_t i=0;i<effects.size();++i) r.effectPriority.try_emplace(std::move(effects[i]),int(i));
    } else if (!list(c,"Image.Thresholds",YR_INI_RULES,YR_INI_MAP,r.thresholds,[](auto v,double& x){
            return Text::ParseReal(v,x) && std::isfinite(x) && x>=0;
        }) || r.types.size()!=r.thresholds.size()) return;
    // Binary search is valid only after strict monotonicity is proved.
    for (size_t i=1;i<r.thresholds.size();++i) if (r.thresholds[i]<=r.thresholds[i-1]) return;
    if (kind==YR_TECHNO_UNIT && list(c,"WaterImage.Types",YR_INI_RULES,YR_INI_MAP,r.water,type) &&
        r.water.size()!=r.types.size()) r.water.clear();
    r.mode=select;
}
void shadows(const Rules& art,Row& r,int kind) {
    std::vector<int> layers,frames;
    const auto number=[](auto text,int& n){return Text::ParseInt(text,n) && n>=-1 && n<65536;};
    Result status{};
    if (!list(art,"ShadowIndices",YR_INI_ART,YR_INI_ART,layers,number,&status)) {
        if (status==Result::Missing && (kind==YR_TECHNO_UNIT || kind==YR_TECHNO_AIRCRAFT)) {
            YRpp::Ini::Read<48>(art.ini,art.section,"ShadowIndex.Frame",YR_INI_ART,YR_INI_ART,[&](auto v) {
                int frame{};
                if (!number(v,frame)) return false;
                r.singleShadowFrame=frame;
                return true;
            });
        }
        return;
    }
    list(art,"ShadowIndices.Frame",YR_INI_ART,YR_INI_ART,frames,number);
    // Coalesce repeated layers at bind time, last frame choice wins.
    std::map<int,int> unique;
    for (size_t i=0;i<layers.size();++i) {
        if (layers[i]<0) return;
        unique[layers[i]]=i<frames.size() ? frames[i] : -1;
    }
    for (const auto& [layer,frame]:unique) {
        r.layers.push_back({layer,frame});
        r.maxFrame=std::max(r.maxFrame,frame);
    }
}
void bind(State& state,const Rules& c,int kind,int index) {
    auto& m=state.models;
    m.effectImages.clear(); // configuration/rebind cannot retain an old list priority
    const uint64_t key=uint64_t(index)*4+kind;
    m.rows.erase(key);
    if (!m.bound) {
        const Rules av{c.ini,"AudioVisual"};
        m.yellow=av.real("ConditionYellow",0.5,0,1);
        m.red=av.real("ConditionRed",0.25,0,m.yellow);
        m.turret=av.flag("DrawTurretShadow",-1);
        const double base=av.real("AirShadowBaseScale",0,0,1.e6);
        m.height=av.flag("HeightShadowScaling",0) && base<=0.98;
        m.shadowLog=base>0 ? -std::log(std::min(base,1.)) : 0.693376137;
        m.overrideAir=base>0 || m.height;
        m.minimum=av.real("HeightShadowScaling.MinScale",0,0,1);
        m.bound=true;
    }
    char image[128]{};
    const Rules art{c.ini,c.text("Image",image)==Result::Applied ? image : c.section};
    Row r;
    const auto scale=[&](const char* tag,double fallback) {
        YRpp::Ini::Read<64>(c.ini,art.section,tag,YR_INI_ART,YR_INI_ART,[&](auto v){
            double x{};
            if (!Text::ParseReal(v,x) || !std::isfinite(x) || x<=0 || x>FLT_MAX) return false;
            fallback=x;return true;
        });
        return fallback;
    };
    r.voxel=scale("Voxel.Scale",1);r.maxVoxel=scale("Voxel.Scale.Max",0);
    r.shp=scale("SHP.Scale",1);
    if (double cap=scale("SHP.Scale.Max",0)) r.shp=std::min(r.shp,cap);
    int turret=m.turret;
    YRpp::Ini::Read<48>(c.ini,art.section,"TurretShadow",YR_INI_ART,YR_INI_ART,
        [&](auto v){return Text::ParseBool(v,turret);});
    r.turret=turret>0;r.suppressTurret=turret==0;
    r.height=c.number("ShadowSizeCharacteristicHeight",-1,0,INT_MAX);
    YRpp::Ini::Read<128>(c.ini,art.section,"TurretOffset",YR_INI_ART,YR_INI_ART,[&](auto v){
        // Native TurretOffset already owns scalar X (including the hybrid's
        // integer /8 fallback). ART pairs and triples supply the local pivot.
        std::array<int32_t,3> p{};
        uint32_t count{};
        if (!YRpp::Ini::List(v,p,count,[](auto token,int32_t& axis) {
            return YRpp::Ini::Integer(token,axis) && axis>=-32768 && axis<=32767;
        }) || count<2) return false;
        r.offset={p[0],p[1],p[2]};r.offsetSet=true;return true;
    });
    // The shared reader hashes the call order even if a local listener declined.
    // A legacy voxel-only host has no operations table for these ART routes.
    if (state.ops) {
        shadows(art,r,kind);
        images(state,c,kind,r);
    }
    if (r.offsetSet || r.turret || r.suppressTurret || r.height>=0 || r.voxel!=1 || r.maxVoxel ||
        r.shp!=1 || r.singleShadowFrame || !r.layers.empty() || r.red || r.yellow || r.waterRed || r.waterYellow || r.mode)
        m.rows.emplace(key,std::move(r));
}
const Row* row(const Models& m,const YR_BEventV1& e) {
    if (e.type_index<0 || !e.actor.registration || !e.actor.generation ||
        (e.owner.generation && e.owner.generation!=e.actor.generation) ||
        unsigned(e.actor.kind)>YR_TECHNO_BUILDING) return nullptr;
    const auto it=m.rows.find(uint64_t(e.type_index)*4+e.actor.kind);
    return it==m.rows.end() ? nullptr : &it->second;
}
int32_t __cdecl moved(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept {
    if (user && e && e->struct_size>=sizeof(*e) && e->stage==YR_B_LAYER_MOVED) {
        auto& cache=static_cast<State*>(user)->models.effectImages;
        cache.erase(e->actor.id);cache.erase(e->target.id);
    }
    return YR_B_PASS;
}
int effectImage(State& s,const YR_BEventV1& e,const Row& rule) noexcept try {
    auto& cache=s.models.effectImages;
    const auto found=cache.find(e.actor.id);
    if (found!=cache.end() && found->second.type==e.type_index &&
        found->second.ref.registration==e.actor.registration && found->second.ref.generation==e.actor.generation &&
        found->second.ref.kind==e.actor.kind) return found->second.index;
    if (!s.layer || !s.models.moved || !s.ops || !s.ops->effect_layer || cache.size()>=65536) return -1;
    YR_BLayerV1 total{sizeof(total)};
    if (s.ops->effect_layer(&e.actor,-1,&total)!=1 || total.struct_size<sizeof(total) || total.count>65536) return -1;
    int best=-1;
    // The service exposes indexed layers rather than a named-effect query.
    // Rebuild only on the first visible query after activation, end, transfer,
    // type conversion, restore or rebinding. Ordinary repaint is a hash lookup.
    // Only this actor's attached layers are inspected, never a world roster.
    for (unsigned i=0;i<total.count;++i) {
        YR_BLayerInfoV1 layer{};
        layer.base.struct_size=sizeof(layer);
        if (s.ops->effect_layer(&e.actor,int(i),&layer.base)!=1 || layer.base.struct_size<sizeof(layer) ||
            layer.base.count!=total.count || !std::memchr(layer.base.name,0,sizeof(layer.base.name))) return -1;
        if (layer.state!=YR_B_LIVE_LAYER) continue;
        const auto it=rule.effectPriority.find(Fold(layer.base.name));
        if (it!=rule.effectPriority.end() && (best<0 || it->second<best)) {
            best=it->second;
            if (!best) break;
        }
    }
    cache.insert_or_assign(e.actor.id,Models::EffectImage{e.actor,e.type_index,best});
    return best;
} catch (...) {return -1;}
int32_t __cdecl decide(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    auto& state=*static_cast<State*>(user);
    const auto& m=state.models;
    const Row* p=row(m,*e);
    if (!p) return YR_B_PASS;
    YR_BReplyV1 r{sizeof(r)};
    if (e->stage==YR_B_SHADOW_LAYERS) {
        if (e->kind<=0 || e->instance<=0) return YR_B_PASS;
        if (p->layers.empty()) {
            const int layer=e->data.picture.frame;
            if (!p->singleShadowFrame || unsigned(layer)>=unsigned(e->kind) ||
                p->singleShadowFrame>=e->instance) return YR_B_PASS;
            // Borrow until the next callback. ReadSelection copies before nested drawing.
            static thread_local YR_BShadowLayerV1 single;
            single={layer,p->singleShadowFrame};
            r.value=1;r.count=1;r.layers=&single;
        } else {
            if (p->layers.back().layer>=e->kind || p->maxFrame>=e->instance) return YR_B_PASS;
            r.value=1;r.count=uint32_t(p->layers.size());r.layers=p->layers.data();
        }
    } else if (e->stage==YR_B_UNIT_ART) {
        const auto& a=e->data.unit_art;
        if (a.struct_size<sizeof(a) || e->kind!=e->actor.kind || e->instance!=e->actor.id ||
            a.health<=0 || a.maximum<=0) return YR_B_PASS;
        const bool wet=e->kind==YR_TECHNO_UNIT && a.water && !a.bridge;
        if (!p->mode) {
            const double ratio=double(a.health)/a.maximum;
            if (ratio>m.yellow) return YR_B_PASS;
            const int yellow=wet ? p->waterYellow : p->yellow;
            const int red=wet ? p->waterRed : p->red;
            r.value=ratio<=m.red && red ? red : yellow;
            if (r.value!=yellow) r.count=yellow;
        } else if (p->mode==5) {
            const int index=effectImage(state,*e,*p);
            if (index<0 || size_t(index)>=p->types.size()) return YR_B_PASS;
            r.value=p->types[index];
            if (wet && size_t(index)<p->water.size()) {r.count=r.value;r.value=p->water[index];}
        } else {
            const double v=p->mode==1 ? a.ammo : p->mode==2 ? a.passengers : p->mode==3 ? a.stored : a.rank;
            if (!std::isfinite(v) || v<0 || (p->mode==4 && v>2)) return YR_B_PASS;
            const auto it=std::upper_bound(p->thresholds.begin(),p->thresholds.end(),v);
            if (it==p->thresholds.begin()) return YR_B_PASS;
            const size_t i=size_t(it-p->thresholds.begin()-1);
            r.value=p->types[i];
            if (wet && i<p->water.size()) {r.count=r.value;r.value=p->water[i];}
        }
        if (!r.value) return YR_B_PASS;
    } else return YR_B_PASS;
    *out=r;return YR_B_SET;
}
double air(const Models& m,const Row* r,const YR_BEventV1& e) {
    const auto& v=e.data.picture_view;
    if (!m.overrideAir || v.size<sizeof(v) || !(v.flags&YR_B_ALTITUDE)) return 1;
    // CPU and DX11 shadow cameras already halve ConsideredAircraft.
    // The event scales the model relative to that native camera.
    const double relative=(v.flags&YR_B_AIRCRAFT_ART) ? 2. : 1.;
    double x=m.shadowLog;
    if (m.height) {
        const int h=r && r->height>=0 ? r->height : v.cruise;
        const int delta=e.actor.kind==YR_TECHNO_AIRCRAFT || (v.flags&YR_B_JET_ART) ? 0 : 208;
        if (h<=0 || v.altitude<0) return 1;
        if (v.altitude<=delta) return relative;
        x*=double(v.altitude-delta)/h;
    } else if (!(v.flags&YR_B_AIRCRAFT_ART)) return 1;
    if (x>745) return relative*m.minimum;
    const double f=x-int(x);
    const double result=std::exp(-double(int(x)))*(12-6*f+f*f)/(12+6*f+f*f);
    return relative*(m.height ? std::max(result,m.minimum) : result);
}
}
