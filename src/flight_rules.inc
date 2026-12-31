// SPDX-License-Identifier: GPL-3.0-or-later
// Rules and map are read once in the existing projectile catalogue pass.
// Resolve references lazily: forward-declared weapons have no stable slot yet.
void BindFlightPlan(State& s,const Rules& c,int index) {
    if (!s.flightRules) return;
    State::FlightPlan plan;
    plan.useDisperseCoord=c.flag("UseDisperseCoord",0)!=0;
    auto& v=plan.profile.bombard.base;
    v.struct_size=sizeof(v);
    v.barriers=(!c.flag("PassThroughBuilding",1) ? 1:0) | (!c.flag("PassThroughVehicles",1) ? 2:0) |
        (c.flag("SubjectToGround",0) ? 4:0);
    v.pass=c.flag("PassDetonate",0);
    v.radius=int(c.real("RetargetRadius",0.,-1.,2048.)*256.);
    v.sync=c.flag("Synchronize",0);
    v.lost=c.number("NoTargetLifeTime",-1,-1,INT_MAX);
    v.cycles=c.number("DisperseCycle",0,-1,INT_MAX);
    const bool air=c.flag("Airburst",0) || c.flag("Splits",0);
    auto list=[&](const char* key,auto add) {
        return YRpp::Ini::Read<4096>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view line) {
            for (int i=0;i<YR_B_FLOW_MAX;++i) {
                auto n=line.find(',');
                auto token=YRpp::Ini::Trim(line.substr(0,n));
                if (token.empty() || token.size()>=96 || !add(token)) return false;
                if (n==line.npos) return true;
                line.remove_prefix(n+1);
            }
            return false;
        });
    };
    if (list("Trajectory.Bombard.TurningPointAnims",[&](auto id){plan.turns.emplace_back(id);return true;})!=Result::Applied)
        plan.turns.clear();
    char trajectory[48]{};
    if (c.text("Trajectory",trajectory)==Result::Applied && !_stricmp(trajectory,"Bombard")) {
        auto point=[&](const char* key,YR_BPointV1& dst) {
            int values[3]{},n=0;
            const auto result=list(key,[&](auto token) {
                int value{};
                if (n==3 || !Text::ParseInt(token,value) || value< -32767 || value>32767) return false;
                values[n++]=value;return true;
            });
            if (result!=Result::Applied || n!=3) return false;
            dst={values[0],values[1],values[2]};
            return true;
        };
        const bool offset=point("Trajectory.OffsetCoord",v.aim_offset);
        v.rotation_axis={0,0,1};
        point("Trajectory.AxisOfRotation",v.rotation_axis);
        v.lead=c.flag("Trajectory.LeadTimeCalculate",0);
        v.lead_max=c.number("Trajectory.LeadTimeMaximum",0,0,INT_MAX);
        v.fan=c.real("Trajectory.RotateCoord",0.,-360.,360.);
        v.mirror=c.flag("Trajectory.MirrorCoord",1);
        v.inaccurate=c.flag("Inaccurate",0);
        // A zero-length linear axis skips the sign draw. The host must
        // sample the fraction first even if there is no aim correction.
        v.bombard=offset || v.lead || v.fan!=0. || v.inaccurate ||
            (c.flag("Trajectory.Bombard.FallScatter.Linear",0) &&
             c.real("Trajectory.Bombard.FallPercentShift",0.,0.,1.)>0.);
    }
    v.interceptable=c.flag("Interceptable",Rules{c.ini,"CombatDamage"}.flag("ProjectileInterceptable",0));
    if (v.interceptable && c.text("Armor",v.armor)!=Result::Applied) v.armor[0]=0;
    if (!plan.useDisperseCoord && !v.interceptable && !v.bombard && !v.barriers && !v.pass && !v.radius && v.lost<0 && !v.sync && !v.cycles && !air && plan.turns.empty()) return;
    v.silent=c.flag("PeacefulVanish",!_stricmp(trajectory,"Engrave") || v.cycles!=0 || c.number("ProximityImpact",0,INT_MIN,INT_MAX)!=0);
    v.interval=c.number("RetargetInterval",1,1,INT_MAX);
    v.houses=4;
    int mask=0;
    if (list("RetargetHouses",[&](auto token) {
        auto is=[&](const char* a){return PhobosRules::Text::detail::EqualIgnoreCase(token,a);};
        if (is("owner") || is("self")) mask|=1;
        else if (is("allies")) mask|=2;
        else if (is("enemies")) mask|=4;
        else if (is("team")) mask|=3;
        else if (is("notself")) mask|=6;
        else if (is("all")) mask|=7;
        else if (!is("none")) return false;
        return true;
    })==Result::Applied) v.houses=mask;
    if (v.pass) {
        char id[96]{};
        if (c.text("PassDetonateWarhead",id)==Result::Applied && _stricmp(id,"none") && _stricmp(id,"<none>")) plan.warhead=id;
        v.local=c.flag("PassDetonateLocal",0);
        v.damage=c.number("PassDetonateDamage",INT_MIN,INT_MIN+1,INT_MAX);
        v.initial=c.number("PassDetonateInitialDelay",0,0,INT_MAX);
        v.delay=c.number("PassDetonateDelay",1,1,INT_MAX);
        v.attenuation=c.real("DamageCountAttenuation",1.,0.,32767.);
        v.edge=c.real("DamageEdgeAttenuation",1.,0.,32767.);
    }
    if (v.cycles) {
        auto integers=[&](const char* key,int* values,int lo,int hi,int fallback) {
            int n=0;
            const auto status=list(key,[&](auto t) {
                int i{};
                if (!Text::ParseInt(t,i) || i<lo || i>hi) return false;
                values[n++]=i;
                return true;
            });
            if (status==Result::Invalid) return -1;
            for (int i=n;i<YR_B_FLOW_MAX;++i) values[i]=n ? values[n-1] : fallback;
            return n;
        };
        v.groups=integers("DisperseCounts",v.count,-1,INT_MAX,0);
        if (v.groups<=0 || integers("DisperseBursts",v.burst,0,4096,0)<=0 ||
            integers("DisperseDelays",v.wait,0,INT_MAX,1)<0 ||
            list("DisperseWeapons",[&](auto name){plan.weapons.emplace_back(name);return true;})!=Result::Applied) {
            plan.weapons.clear();v.cycles=v.groups=0;
        } else {
            v.weapons=int(plan.weapons.size());
            v.start=c.number("DisperseInitialDelay",0,0,INT_MAX);
            v.range=int(256.*c.real("DisperseEffectiveRange",0.,-1.,2048.));
            v.separate=c.flag("DisperseSeparate",0);
            if (v.separate) v.groups=v.weapons;
            v.suicide=c.flag("DisperseSuicide",1);
            char path[48]{},facing[48]{};
            c.text("Trajectory",path);c.text("Trajectory.BulletFacing",facing);
            v.fromFirer=c.flag("DisperseFromFirer",!_stricmp(path,"Tracing") || !_stricmp(path,"Engrave"));
            if (!v.fromFirer && *path && *facing && _stricmp(facing,"Velocity") && _stricmp(facing,"Spin") &&
                c.flag("DisperseFaceCheck",0)) v.face=2048+256*c.number("Trajectory.BulletROT",0,0,127);
            int offset[YR_B_FLOW_MAX]{};
            if (integers("DisperseCoord",offset,-32767,32767,0)==3) v.offset={offset[0],offset[1],offset[2]};
            v.force=c.flag("DisperseForceFire",1);
            v.retarget=c.flag("DisperseRetarget",0);
            v.location=c.flag("DisperseLocation",0);
            v.tendency=c.flag("DisperseTendency",0);
            v.holistic=c.flag("DisperseHolistic",0);
            v.marginal=c.flag("DisperseMarginal",0);
            if (v.marginal || v.retarget) for (int i=0;i<v.weapons;++i) {
                const Rules weapon{c.ini,plan.weapons[i].c_str()};
                v.house_mask[i]=WeaponFilter::Mask(weapon,"CanTargetHouses",WeaponFilter::List::Houses,15);
            }
            v.repeat=c.flag("DisperseDoRepeat",0);
        }
    }
    if (air) {
        const Rules g{c.ini,"CombatDamage"};
        v.atTarget=c.flag("Airburst.TargetAsSource",0);
        v.skipHeight=c.flag("Airburst.TargetAsSource.SkipHeight",g.flag("Airburst.TargetAsSource.SkipHeight",0));
        v.head=c.flag("AirburstWeapon.HeadToTarget",g.flag("AirburstWeapon.HeadToTarget",0));
        v.firepower=c.flag("AirburstWeapon.ApplyFirepowerMult",g.flag("AirburstWeapon.ApplyFirepowerMult",0));
        v.segments=c.number("AirburstWeapon.RadialFireSegments",0,0,65536);
        v.minimum=int(256.*c.real("AirburstWeapon.SourceScatterMin",0.,0.,2048.));
        v.maximum=int(256.*c.real("AirburstWeapon.SourceScatterMax",0.,0.,2048.));
        if (v.minimum>v.maximum) std::swap(v.minimum,v.maximum);
    }
    s.flightPlans.emplace(index,std::move(plan));
}
int32_t __cdecl FlightRules(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_FLIGHT_RULES || e->type_index<0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (!s.chutesReady || s.flightPlans.empty() || !s.ops || !s.ops->asset) return YR_B_PASS;
    const auto it=s.flightPlans.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
    if (it==s.flightPlans.end()) return YR_B_PASS;
    auto& plan=it->second;
    auto& v=plan.profile.bombard.base;
    const auto gen=e->owner.generation ? e->owner.generation : e->actor.generation;
    if (!gen) return YR_B_PASS;
    if (plan.generation!=gen) {
        v.warhead=plan.warhead.empty() ? -1 : s.ops->asset(gen,YR_TYPE_WARHEAD,plan.warhead.c_str(),-1);
        for (int i=0;i<v.weapons;++i) v.weapon[i]=s.ops->asset(gen,YR_TYPE_WEAPON,plan.weapons[i].c_str(),-1);
        v.turnCount=0;
        for (const auto& name:plan.turns) {
            const int slot=s.ops->asset(gen,YR_TYPE_ANIM,name.c_str(),-1);
            if (slot>=0) v.turnAnim[v.turnCount++]=slot;
        }
        plan.generation=gen;
    }
    // The plan is shared by every projectile of this type. Keep the
    // per-shot search mode in this reply only, never in the shared plan.
    out->count=v.retarget ? YR_B_DISPERSE_HOUSES:0;
    if (plan.useDisperseCoord) out->count|=YR_B_USE_DISPERSE_COORD;
    if ((v.radius>0 || v.sync) && e->instance>0 && s.refs) {
        const auto missile=s.missiles.find(it->first);
        if (missile!=s.missiles.end()) {
            const auto live=s.flights.shots.find(e->instance);
            YR_ObjectRefV1 key{};
            if (live!=s.flights.shots.end() && s.refs->find &&
                s.refs->find(YR_REF_BULLET,e->instance,&key)==1 && key.kind==YR_REF_BULLET &&
                key.id==e->instance && key.generation==gen && key.generation==live->second.ref.generation &&
                key.registration==live->second.ref.registration)
                out->count|=missile->second.searchFlags(live->second.data);
        }
    }
    out->flight_rules=&v;out->value=1;return YR_B_SET;
}
