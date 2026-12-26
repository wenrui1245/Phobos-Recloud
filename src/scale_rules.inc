// SPDX-License-Identifier: GPL-3.0-or-later
// Private to the simulation module. General object execution stays in the host.
bool ReadAffect(const Rules&,PhobosScale::Hit&);
void ConfigureScale(State& s,const Rules& c,int index) {
    PhobosScale::Hit p;
    p.duration=c.number("VoxelScale.Duration",0,0,INT_MAX);
    if (!p.duration) return;
    p.factor=c.real("VoxelScale.Factor",1.,0.,1.);
    p.minimum=c.real("VoxelScale.Min",.25,-DBL_MAX,DBL_MAX);
    if (!(p.factor>0. && p.factor<1. && p.minimum>0. && p.minimum<=1.)) return;
    p.transition=(std::max)(0,c.number("VoxelScale.Transition",15,INT_MIN,INT_MAX));
    if (ReadAffect(c,p)) s.scaleHits.insert_or_assign(index,p);
}
bool ReadAffect(const Rules& c,PhobosScale::Hit& p) {
    p.verses=c.flag("EffectsRequireVerses",1)!=0;
    p.air=c.flag("AffectsAir",1)!=0;
    p.ground=c.flag("AffectsGround",1)!=0;
    p.allies=c.flag("AffectsAllies",1)!=0;
    p.owner=c.flag("AffectsOwner",p.allies)!=0;
    p.enemies=c.flag("AffectsEnemies",1)!=0;
    p.above=c.real("AffectsAbovePercent",0.,0.,1.);
    p.below=c.real("AffectsBelowPercent",1.,0.,1.);
    p.invoker=c.flag("AffectsInvokerOnly",0)!=0;
    p.reverse=c.flag("AffectsInvokerOnly.Reverse",0)!=0;
    const Rules damage{c.ini,"CombatDamage"};
    p.ignore=c.flag("AffectsInvokerOnly.IgnoreInvokerState",
        damage.flag("AffectsInvokerOnly.IgnoreInvokerState",1))!=0;
    p.neutral=c.flag("AffectsNeutral",1)!=0;
    p.harmless=c.flag("AffectsHarmless",1)!=0;
    const auto result=YRpp::Ini::Read<256>(c.ini,c.section,"AffectsVeterancy",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view text) {
            int mask=0;
            // Bind once. Each token adds to the same three-bit rank mask.
            for (;;) {
                const auto end=text.find(',');
                const auto name=YRpp::Ini::Trim(text.substr(0,end));
                using PhobosRules::Text::detail::EqualIgnoreCase;
                if (EqualIgnoreCase(name,"rookie")) mask|=1;
                else if (EqualIgnoreCase(name,"veteran")) mask|=2;
                else if (EqualIgnoreCase(name,"elite")) mask|=4;
                else if (EqualIgnoreCase(name,"all")) mask=7;
                else if (!EqualIgnoreCase(name,"none")) return false;
                if (end==text.npos) break;
                text.remove_prefix(end+1);
            }
            p.ranks=mask;
            return true;
        });
    return result!=Result::Invalid && p.ranks;
}
bool HasScaleWatch(const State& s,const YR_TechnoRefV1& a,int type) {
    return a.registration && a.generation && type>=0 &&
        (a.kind==YR_TECHNO_UNIT || a.kind==YR_TECHNO_AIRCRAFT) &&
        s.scaleTypes.contains(uint64_t(type)*4+a.kind);
}
void PostTiming(State&,const YR_BEventV1&) noexcept;
void HitScale(State& s,const YR_BEventV1& e) {
    if (e.kind!=YR_B_AT_DETONATION || s.scaleHits.empty() || !e.target.registration || !e.target.generation ||
        (e.actor.registration && e.actor.generation!=e.target.generation) ||
        (e.owner.generation && e.owner.generation!=e.target.generation) ||
        e.instance<0 || !(e.instance&YR_B_TIMING_FACTS) || (e.instance&YR_B_TIMING_WARPING) ||
        !(e.instance&YR_B_TIMING_VOXEL) || !s.reader || !s.ops) return;
    const auto& h=e.data.hit_policy;
    const auto gen=e.target.generation;
    const int index=s.ops->asset(gen,YR_TYPE_WARHEAD,nullptr,e.type_index);
    const auto it=s.scaleHits.find(index);
    if (it==s.scaleHits.end()) return;
    const auto& p=it->second;
    if (p.verses && !(e.instance&YR_B_TIMING_NONZERO)) return;
    if (h.maximum<=0 || h.health<=0) return;
    const auto fraction=double(h.health)/h.maximum;
    if (fraction<=p.above || fraction>p.below) return;
    if (p.invoker && (!e.actor.registration ? p.ignore :
        ((e.actor.id==e.target.id && e.actor.registration==e.target.registration)==p.reverse))) return;
    YR_TechnoSnapshotV1 target{};
    if (s.reader->read(&e.target,YR_TECHNO_ANY_TYPE,&target)!=YR_TECHNO_OK ||
        !HasScaleWatch(s,e.target,target.type_index)) return;
    if (p.ranks!=7) {
        YR_ActorConditionV1 condition{};
        if (s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_condition)+sizeof(s.reader->read_condition) ||
            !s.reader->read_condition || s.reader->read_condition(&e.target,target.type_index,&condition)!=YR_TECHNO_OK ||
            unsigned(condition.rank)>2 || !(p.ranks&(1<<condition.rank))) return;
    }
    // CanTargetHouse ignores both of these filters for ownerless damage.
    if (e.owner.id>=0 && !p.neutral) {
        YR_OwnerInfoV1 owner{};
        if (s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) ||
            !s.reader->read_owner || s.reader->read_owner(&e.target,&owner)!=YR_TECHNO_OK ||
            (owner.flags&YR_OWNER_NEUTRAL_ID)) return;
    }
    if (e.owner.id>=0 && !p.harmless) {
        constexpr int harmlessMission=23;
        YR_BActorV1 actor{sizeof(actor)};
        if (!s.ops->actor || s.ops->actor(&e.target,-1,&actor)!=1 ||
            actor.mission<0 || actor.mission==harmlessMission) return;
    }
    if (e.owner.id>=0 || (p.verses && (!p.air || !p.ground))) {
        if (s.ops->struct_size<offsetof(YR_BOperationsV1,target_facts)+sizeof(s.ops->target_facts) ||
            !s.ops->target_facts) return;
        YR_BTargetFactsV1 facts{sizeof(facts)};
        const auto viewer=e.owner.id>=0 ? e.owner : h.victim;
        if (s.ops->target_facts(viewer,nullptr,&e.target,-1,index,&facts)!=1 || facts.warping) return;
        if (e.owner.id>=0 && !(facts.owner.id==e.owner.id ? p.owner : facts.allied ? p.allies : p.enemies)) return;
        if (p.verses && !(facts.air ? p.air : p.ground)) return;
    }
    s.scales.hit(e.target,target.type_index,e.tick,p);
}
namespace MotionArt { void PublishAttached(State&,const YR_BEventV1&,const PhobosTrails::Runtime::List&); }
void PublishScale(State& s,const YR_BEventV1& e) {
    if (e.tick<0 || e.actor.id<=0 || e.instance<0 || !(e.instance&YR_B_TIMING_FACTS) ||
        !s.ops || !s.ops->effect_layer) return;
    const bool scaling=(e.instance&YR_B_TIMING_VOXEL) && HasScaleWatch(s,e.actor,e.type_index);
    const bool trails=PhobosAttach::Trails() || (!s.trails.attached.empty() && s.trails.attached.count(uint32_t(e.actor.id))) || s.motionArt.needsAttached(e.actor.id);
    if (!scaling && !trails) return;
    double product=1.;
    int transition=0;
    PhobosTrails::Runtime::List mounts,animated;
    YR_BLayerV1 list{sizeof(list)};
    bool valid=s.ops->effect_layer(&e.actor,-1,&list)==1 &&
        list.struct_size>=sizeof(list) && list.count<=1048576;
    // One ordered walk on committed changes only. Reuse it for AE trail
    // mounts rather than query a recipient's leases again on each motion tick.
    for (unsigned i=0;valid && i<list.count;++i) {
        YR_BLayerIdentityV1 identity{};
        auto& info=identity.base.base;
        info.base.struct_size=sizeof(identity);
        valid=s.ops->effect_layer(&e.actor,int(i),&info.base)==1 &&
            info.base.struct_size>=sizeof(info) && info.base.count==list.count &&
            info.state>YR_B_UNKNOWN_LAYER && info.state<=YR_B_RESTART_LAYER &&
            info.base.name[0] && std::memchr(info.base.name,0,sizeof(info.base.name));
        if (valid && scaling && info.state==YR_B_LIVE_LAYER)
            PhobosAttach::Scale(info.base.name,product,transition);
        // Mix constructs the extra trail with the lease and removes it in
        // its destructor: waiting, recreating and powered-off leases keep it.
        if (valid && trails && info.state!=YR_B_ENDED_LAYER)
            if (const auto* style=PhobosAttach::Trail(info.base.name)) {
                auto mount=*style;
                mount.lease=info.base.struct_size>=sizeof(identity) ? identity.serial : 0;
                if (mount.animation) animated.push_back(std::move(mount));
                else mounts.push_back(std::move(mount));
            }
    }
    // A failed read invalidates every borrowed AE-derived mount/factor.
    if (trails) {
        s.trails.setAttached(e.actor,valid ? std::move(mounts) : PhobosTrails::Runtime::List{});
        if (!valid) animated.clear();
        MotionArt::PublishAttached(s,e,animated);
    }
    if (!scaling) return;
    if (!valid) {s.scales.invalidate(e.actor,e.type_index,e.tick);return;}
    product=std::clamp(product,double((std::numeric_limits<float>::denorm_min)()),
        double((std::numeric_limits<float>::max)()));
    s.scales.layers(e.actor,e.type_index,e.tick,product,transition);
}
int32_t __cdecl ScaleEvent(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out))
        return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (e->stage==YR_B_TARGET_TIMING) {PostTiming(s,*e);HitScale(s,*e);return YR_B_PASS;}
    if (e->stage==YR_B_LAYER_PUBLISHED) {PublishScale(s,*e);return YR_B_PASS;}
    const auto* model=Model::row(s.models,*e);
    const bool pivot=e->stage==YR_B_PIVOT && model && model->offsetSet;
    const bool part=e->stage==YR_B_PART_SHADOW;
    const bool shp=e->stage==YR_B_SHP;
    const bool shadow=part || e->stage==YR_B_SHADOW;
    if (shp && !model) return YR_B_PASS;
    double factor=shp ? model->shp : s.scales.scale(e->actor,e->type_index,e->tick)/1000.;
    // ART caps apply to the complete product, including the live transition.
    // A clamped 1.0 is still a deliberate replacement of a non-neutral AE.
    bool replaceSHP=false;
    if (shp) {
        const auto& v=e->data.shp_view;
        if (v.size>=sizeof(v) && (v.flags&YR_B_SHP_AE) && !(v.flags&YR_B_VOXEL_ART) &&
            e->actor.kind==YR_TECHNO_UNIT && v.effect>0. && std::isfinite(v.effect)) {
            factor*=v.effect;
            replaceSHP=v.effect!=1.;
        }
        if (model->maxShp) factor=std::min(factor,model->maxShp);
    }
    // PartShadow is opt-in. Static scaling alone must not create a
    // turret silhouette. Preserve an older active dynamic-scale reply.
    if (part && ((model && model->suppressTurret) || (factor==1 && (!model || !model->turret))))
        return YR_B_PASS;
    if (!shp && model) {
        factor*=model->voxel;
        if (model->maxVoxel) factor=std::min(factor,model->maxVoxel);
    }
    if (shadow) factor*=Model::air(s.models,model,*e);
    const int scale=int(std::clamp(1000.*factor,1.,8000.)+0.5);
    if (scale==1000 && !replaceSHP && !pivot && !(part && model && model->turret)) return YR_B_PASS;
    if (e->stage==YR_B_PIVOT && e->kind>=1 && e->kind<=5) {
        out->value=1;out->dx=scale;
        const auto& v=pivot ? model->offset : e->position;
        out->vx=v.x;out->vy=v.y;out->vz=v.z;
    } else if (e->stage==YR_B_PART_SHADOW) {
        const auto& p=e->data.picture;
        if (p.palette<0 || p.palette>=p.image || p.frame<0 || p.frame>=p.maximum) return YR_B_PASS;
        out->value=1;out->dx=p.palette;out->dy=-1;out->vx=scale;
    } else if (shp || e->stage==YR_B_VOXEL || e->stage==YR_B_SHADOW) {
        const auto& p=e->data.picture;
        if (p.frame<0 || p.frame>65535) return YR_B_PASS;
        out->value=p.frame;out->vx=scale;
    } else return YR_B_PASS;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
