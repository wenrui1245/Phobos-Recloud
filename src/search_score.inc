// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Hooks.cpp, Hooks.TargetEvaluation.cpp, Hooks.Misc.cpp.
// Parse both ordered layers once. Preserve the previous layer on invalid lists.
void BindScore(State::SearchPolicy& p,const Rules& c,const Rules& g,int kind,int index) {
    const auto key=uint64_t(index)*4+kind;
    if(c.flag("AlwaysConsideredThreat",0)) p.alwaysThreat.insert(key);
    else p.alwaysThreat.erase(key);
    State::SearchPolicy::Score t{};
    char zone[32]{};
    c.text("TargetZoneScanType",zone);
    t.zone=!_stricmp(zone,"any") ? 1 : !_stricmp(zone,"inrange") ? 2 : 0;
    t.area=int(c.real("AreaGuardRange",-1.,0.,256.)*256.+.5);
    if(t.area<0) t.area=-1;
    t.cap=int(c.real("MaxGuardRange",16.,0.,256.)*256.+.5);
    auto number=[&](const char* key) {
        return c.real(key,g.real(key,0.,-INT_MAX,INT_MAX),-INT_MAX,INT_MAX);
    };
    t.threat=number("ExtraThreat.IsThreat");
    t.range=number("ExtraThreat.InRange");
    t.distance=number("ExtraThreatCoefficient.InRangeDistance");
    t.facing=kind==YR_TECHNO_INFANTRY ? 0. : number("ExtraThreatCoefficient.Facing");
    t.lastDistance=number("ExtraThreatCoefficient.DistanceToLastTarget");
    if(c.flag("TargetExtraThreat",0)==1) {
        t.turret=c.flag("TargetExtraThreat.Turret",1)==1;
        auto list=[&](const char* key,std::vector<double>& dst,bool angle) {
            YRpp::Ini::Read<4096>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
                std::vector<double> row;
                for (;;) {
                    const auto pos=v.find(',');
                    double f{};
                    if (!Text::ParseReal(YRpp::Ini::Trim(v.substr(0,pos)),f) || !std::isfinite(f) ||
                        (!angle && f<0.)) return false;
                    row.push_back(f);
                    if(pos==v.npos) break;
                    v.remove_prefix(pos+1);
                }
                dst.swap(row);
                return true;
            });
        };
        std::vector<double> angles,mults;
        list("TargetExtraThreat.Angles",angles,true);
        list("TargetExtraThreat.Multipliers",mults,false);
        // Only the first matching angle can win. Discard dominated thresholds
        // but retain the original index into the multiplier list.
        if(!mults.empty()) {
            for(size_t i=0;i<angles.size();++i) {
                const double d=angles[i]*(65536./360.)+.5;
                const int a=d<=0 ? 0 : d>=65535 ? 65535 : int(d);
                if(t.steps.empty() || a>t.steps.back().first)
                    t.steps.emplace_back(a,mults[(std::min)(i,mults.size()-1)]);
            }
            t.tail=mults[(std::min)(angles.size(),mults.size()-1)];
        }
    }
    auto& tab=p.scores[kind];
    if(!t.zone && t.area<0 && t.cap==4096 && !t.threat && !t.range && !t.distance && !t.facing && !t.lastDistance && t.tail<0)
        tab.erase(c.section);
    else tab.insert_or_assign(c.section,std::move(t));
}

// A06 SEARCH returns the native fire verdict or -2 for an unarmed target.
// A mobile opponent may close the gap. A stationary building cannot.
bool Threatens(const State& s,const YR_BEventV1& e) noexcept {
    constexpr int illegal=5,range=8,last=11;
    const auto& q=e.data.search;
    if(q.reverse_slot>=0 && unsigned(q.reverse_error)<=last && q.reverse_error!=illegal &&
        (q.reverse_error!=range || e.target.kind!=YR_TECHNO_BUILDING)) return true;
    // Only a negative native verdict needs the optional current type lookup.
    if(s.search.alwaysThreat.empty() || !s.reader || !s.reader->read) return false;
    YR_TechnoSnapshotV1 target{};
    return s.reader->read(&e.target,YR_TECHNO_ANY_TYPE,&target)==YR_TECHNO_OK &&
        target.strength>0 && target.type_index>=0 && !(target.flags&YR_TECHNO_IN_LIMBO) &&
        s.search.alwaysThreat.contains(uint64_t(target.type_index)*4+e.target.kind);
}

int32_t __cdecl ScoreEvent(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_SEARCH || unsigned(e->actor.kind)>YR_TECHNO_BUILDING ||
        !e->actor.registration || !e->actor.generation || e->actor.id<=0) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto& q=e->data.search;
    if (!s.searchScore || !q.type_name || !*q.type_name) return YR_B_PASS;
    const auto& tab=s.search.scores[e->actor.kind];
    const auto it=tab.find(q.type_name);
    if(it==tab.end()) return YR_B_PASS;
    const auto& t=it->second;
    auto set=[&](int n){out->value=n;return YR_B_SET;};
    if(e->kind==YR_B_SEARCH_RANGE_RAW) {
        if(unsigned(e->instance)>2 || e->original<0 || q.configured<0 || q.distance<0) return YR_B_PASS;
        const bool area=q.mission==11 && t.area>=0;
        if(!e->instance) return area ? set(t.area) : YR_B_PASS;
        const int base=area ? t.area : q.configured;
        const int64_t effective=int64_t(base ? base : q.distance)*2;
        const int capped=int((std::min)(effective,int64_t(t.cap)));
        return set(e->instance==2 ? (std::max)(1792,capped) : capped);
    }
    if(e->kind==YR_B_SEARCH_RANGE) {
        if(unsigned(e->instance)>2 || e->original<0 || q.configured<0) return YR_B_PASS;
        const bool area=q.mission==11 && t.area>=0;
        if(!e->instance) return area ? set(t.area) : YR_B_PASS;
        if(!area && t.cap==4096) return YR_B_PASS;
        int base=area ? t.area : q.configured;
        if(!base) {
            // Native fallback already includes dynamic range modifiers.
            // Never infer the unclamped value from a saturated score.
            if(area && q.configured) {
                // Explicit zero overrides a nonzero GuardRange. Native used
                // the latter, so only constant outcomes are knowable here.
                if(e->instance==1 && !t.cap) return set(0);
                if(e->instance==2 && t.cap==1792) return set(1792);
                return YR_B_PASS;
            }
            if(e->original>=4096 && t.cap>4096) return YR_B_PASS;
            if(e->instance==2 && e->original==1792 && t.cap<1792) return YR_B_PASS;
            return set((std::min)(e->original,t.cap));
        }
        if(base<0 || base>INT_MAX/2) return YR_B_PASS;
        return set(e->instance==2 && base*2<1792 ? 1792 : (std::min)(base*2,t.cap));
    }
    if(!e->target.registration || e->target.generation!=e->actor.generation || e->target.id<=0 ||
        unsigned(e->target.kind)>YR_TECHNO_BUILDING || e->target.id==e->actor.id) return YR_B_PASS;
    if(e->kind==YR_B_SEARCH_ZONE)
        return q.zone!=-1 && q.zone!=q.target_zone && t.zone ? set(t.zone) : YR_B_PASS;
    const bool range=t.range || t.distance;
    const bool bonus=t.threat || range || t.facing || t.lastDistance;
    if(e->kind==YR_B_SEARCH_REQUEST)
        return bonus ? set(1 | (t.threat ? 2 : 0) | (range ? 4 : 0)) : YR_B_PASS;
    const bool sec=e->actor.kind==YR_TECHNO_AIRCRAFT || (e->actor.kind==YR_TECHNO_UNIT &&
        q.turret && (e->kind==YR_B_SEARCH_BONUS || e->kind==YR_B_SEARCH_BONUS_REAL || t.turret));
    const int facing=sec ? q.secondary : q.primary;
    const bool angle=e->kind==YR_B_SEARCH_FINAL || t.facing;
    if(angle && (unsigned(facing)>65535 || unsigned(q.bearing)>65535)) return YR_B_PASS;
    const int delta=angle ? 32768-std::abs(std::abs(q.bearing-facing)-32768) : 0;
    if((e->kind==YR_B_SEARCH_BONUS || e->kind==YR_B_SEARCH_BONUS_REAL) && bonus) {
        if(range && (unsigned(q.in_range)>1 || q.distance<0)) return YR_B_PASS;
        if(t.threat && q.reverse_error!=-2 && (q.reverse_slot<0 || unsigned(q.reverse_error)>11))
            return YR_B_PASS;
        double add=t.threat && Threatens(s,*e) ? t.threat : 0.;
        if(range && q.in_range==1) add+=t.range+q.distance/256.*t.distance;
        add+=delta*t.facing;
        if(e->kind==YR_B_SEARCH_BONUS_REAL) {
            if(e->instance>=0) add+=e->instance/256.*t.lastDistance;
            const double total=q.native_score+add;
            if(!std::isfinite(total)) return YR_B_PASS;
            out->value=1;out->vx=(std::clamp)(total,double(INT_MIN),double(INT_MAX));
            return YR_B_SET;
        }
        return add>=-INT_MAX && add<=INT_MAX ? set(int(add)) : YR_B_PASS;
    }
    if(e->kind!=YR_B_SEARCH_FINAL || t.tail<0. || e->original<0) return YR_B_PASS;
    const auto hit=std::lower_bound(t.steps.begin(),t.steps.end(),delta,
        [](const auto& step,int n){return step.first<n;});
    const double total=e->original*(hit==t.steps.end() ? t.tail : hit->second);
    return total>=0. && total<=INT_MAX ? set(int(total)) : YR_B_PASS;
}
