// SPDX-License-Identifier: GPL-3.0-or-later
// Mix SWType/FireSuperWeapon.cpp, SWHelpers.cpp and GeneralUtils::ChooseOneWeighted.
// Config-only name resolution. The host owns the commit, recursion limits and RNG.
namespace SuperPlans {
// SDK A03 yrpp_b_api.h, optional on top of the original SW_PLAN prefix.
// A pre-A03 host reports zero or an unknown negative sentinel.
void clear(SuperPrograms& p) {
    p.radii.clear();
    p.pulseSlots.clear();
    p.requirements.clear();
    p.watched.clear();
    p.sequence[0].clear();
    p.sequence[1].clear();
    p.sequence[2].clear();
}

template<class Fn>
Result list(const Rules& c,const char* key,Fn parse,unsigned limit=YR_B_LIST_LIMIT,unsigned only=0) {
    const auto read=[&](uint32_t layer) {
        return YRpp::Ini::Read<4096>(c.ini,c.section,key,layer,layer,[&](std::string_view text) {
            for (unsigned i=0;i<limit;++i) {
                const auto split=text.find(',');
                const auto token=YRpp::Ini::Trim(text.substr(0,split));
                if (token.empty() || !parse(token,i)) return false;
                if (split==text.npos) return true;
                text.remove_prefix(split+1);
            }
            return false;
        });
    };
    if (only) return read(only);
    const auto map=read(YR_INI_MAP);
    return map==Result::Missing ? read(YR_INI_RULES) : map;
}

// Keep the original float accumulation and strict threshold comparison.
// Thresholds are monotone for nonnegative weights. Surplus outcomes are misses.
Result weights(const Rules& c,const std::string& key,uint32_t layer,std::vector<float>& out) {
    return YRpp::Ini::Read<4096>(c.ini,c.section,key.c_str(),layer,layer,[&](std::string_view text) {
        float sum=0;
        for (;;) {
            const auto split=text.find(',');
            int weight{};
            if (!YRpp::Ini::Integer(text.substr(0,split),weight) || weight<0) return false;
            sum+=weight;
            out.push_back(sum);
            if (split==text.npos) break;
            text.remove_prefix(split+1);
        }
        if (sum>0) for (auto& v:out) v/=sum;
        return true;
    });
}

bool rolls(const Rules& c,const std::string& prefix,SuperSequence& p) {
    const auto base=prefix+".RandomWeights";
    for (auto layer:{YR_INI_RULES,YR_INI_MAP}) {
        for (unsigned i=0;i<YR_B_LIST_LIMIT;++i) {
            std::vector<float> row;
            const auto status=weights(c,base+std::to_string(i),layer,row);
            if (status==Result::Missing) break;
            if (status==Result::Invalid) return false;
            if (i==p.thresholds.size()) p.thresholds.push_back(std::move(row));
            else p.thresholds[i]=std::move(row);
        }
        std::vector<float> first;
        const auto status=weights(c,base,layer,first);
        if (status==Result::Invalid) return false;
        if (status==Result::Applied) {
            if (p.thresholds.empty()) p.thresholds.push_back(std::move(first));
            else p.thresholds.front()=std::move(first);
        }
    }
    if (p.thresholds.empty()) return true;
    const auto status=list(c,(prefix+".RollChances").c_str(),[&](auto text,unsigned) {
        double value{};
        if (!Text::ParseReal(text,value) || !(value>=0 && value<=1)) return false;
        p.chances.push_back(float(value));
        return true;
    });
    if (status==Result::Missing) p.chances.push_back(1.f);
    return status!=Result::Invalid;
}

#include "super_requirements.inc"

int32_t __cdecl pulseSlot(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_PULSE_SLOT || e->kind<YR_B_PULSE_CANDIDATE || e->kind>YR_B_PULSE_FIRE ||
        e->type_index<0 || !e->owner.generation || e->owner.id<0) return YR_B_PASS;
    // TargetSelf detonates the host weapon directly, without the
    // deferred EMP cannon mission that consumes WeaponIndex.
    if (e->data.cannon.self) return YR_B_PASS;
    const auto& p=static_cast<State*>(user)->supers;
    if (!p.pulse) return YR_B_PASS;
    const auto it=p.pulseSlots.find(e->type_index);
    if (it==p.pulseSlots.end()) return YR_B_PASS;
    out->value=it->second;
    return YR_B_SET; // keep later vetoes, including an invalid site at fire time
}

struct Catalog {
    std::vector<std::pair<int,std::string>> names;
    std::unordered_map<std::string,int> index;
    void add(const char* id,int slot) {
        names.emplace_back(slot,id);
        auto [it,unique]=index.try_emplace(Fold(id),slot);
        if (!unique) it->second=-1;
    }

    void bindOne(State& s,const Rules& c,int slot,int phase) const {
        const char* key=phase==0 ? "LimboDelivery.Types" : phase==1 ? "SW.Next":"SW.Link";
        SuperSequence seq;
        int initialFlag=-1;
        if (list(c,key,[&](auto name,unsigned) {
            if (!phase && !IndexBuildings(s)) return false;
            const auto& ids=phase ? index:s.buildings;
            const auto it=ids.find(Fold(name));
            if (it==ids.end() || it->second<0) return true; // Mix skips unknown names.
            if (phase==2) {
                const std::string target(name);
                initialFlag=Rules{c.ini,target.c_str()}.flag("SW.InitialReady",0) ? YR_B_READY_NEW:YR_B_RESET_NEW;
            }
            seq.rows.push_back({it->second,YR_B_PLAN_STORE,phase ? initialFlag : -2});
            return true;
        })!=Result::Applied || seq.rows.empty()) return;
        if (!phase) {
            // -2 = omitted, inherits the previous winning row. Explicit -1 resets the group.
            if (list(c,"LimboDelivery.IDs",[&](auto text,unsigned i) {
                int group{};
                if (!YRpp::Ini::Integer(text,group) || group< -1) return false;
                if (i<seq.rows.size()) seq.rows[i].flags=group;
                return true;
            })==Result::Invalid) return;
        } else {
            int action=YR_B_PLAN_ADJUST,flags=0;
            if (phase==1) {
                action=c.flag("SW.Next.RealLaunch",1) ? YR_B_SW_FIRE:YR_B_SW_STRIKE;
                if (c.flag("SW.Next.IgnoreInhibitors",0)) flags|=YR_B_IGNORE_INHIBITORS;
                if (c.flag("SW.Next.IgnoreDesignators",1)) flags|=YR_B_IGNORE_DESIGNATORS;
            } else {
                if (c.flag("SW.Link.Grant",0)) flags|=YR_B_GRANT_ONCE;
                if (c.flag("SW.Link.Reset",0)) flags|=YR_B_RESET_CHARGE;
                else if (c.flag("SW.Link.Ready",0)) flags|=YR_B_READY_CHARGE;
            }
            for (auto& r:seq.rows) {
                r.action=action;
                if (phase==2 && flags==YR_B_GRANT_ONCE) {
                    seq.needsReadyNew|=r.flags==YR_B_READY_NEW;
                    r.flags|=flags;
                } else r.flags=flags;
            }
        }
        if (!rolls(c,phase ? key:"LimboDelivery",seq)) return;
        if (phase==2 && !seq.rows.front().flags && seq.thresholds.empty()) return;
        if (!phase) {
            int group=-1;
            // Bind once. In weighted mode any row can be the first winner.
            for (auto& row:seq.rows) {
                if (row.flags!=-2) group=row.flags;
                else if (seq.thresholds.empty()) row.flags=group;
                seq.needsUngrouped|=row.flags<0;
            }
        }
        if (s.supers.selected.size()<seq.chances.size()) s.supers.selected.resize(seq.chances.size());
        s.supers.sequence[phase].emplace(slot,std::move(seq));
    }

    void bind(State& s,const YR_SidebarConfigV2& cfg) const {
        // Forward references require the complete reverse index. Iterate in
        // catalog order (not hash order) so configuration reads stay stable.
        for (const auto& [slot,name]:names) {
            const Rules c{cfg,name.c_str()};
            if (s.supers.eligible) bindRequirements(s,c,slot);
            if (s.supers.plan) bindOne(s,c,slot,0);
            if (s.supers.next) bindOne(s,c,slot,1);
            if (s.supers.plan) bindOne(s,c,slot,2);
        }
    }
};

int32_t __cdecl decide(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !e->owner.generation || e->owner.id<0 || e->type_index<0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& p=s.supers;
    if (!s.strikeReady) return YR_B_PASS;
    int phase;
    if (e->stage==YR_B_SW_PLAN && p.plan && unsigned(e->kind)<=3)
        phase=(e->kind&YR_B_PLAN_AFTER) ? 2:0;
    else if (e->stage==YR_B_SUCCESSORS && p.next && unsigned(e->kind)<=1) phase=1;
    else return YR_B_PASS;
    const auto& programs=p.sequence[phase];
    const auto it=programs.find(e->type_index);
    if (it==programs.end()) return YR_B_PASS;
    const auto& seq=it->second;
    // Decline mixed lists before reserving synchronized rolls.
    if (seq.needsUngrouped && (e->original<0 || !(e->original&YR_B_CAN_UNGROUPED))) return YR_B_PASS;
    if (seq.needsReadyNew && (e->original<0 || !(e->original&YR_B_CAN_READY_NEW))) return YR_B_PASS;
    out->vz=YR_B_WIDE;
    const bool sampled=e->current==YR_B_ROLLS_READY;
    if (seq.thresholds.empty()) {
        if (sampled) return YR_B_PASS;
        out->count=uint32_t(seq.rows.size());
        out->successors=seq.rows.data();
        return YR_B_STOP;
    }
    if (!sampled) {
        out->value=YR_B_REQUEST_ROLLS;
        out->count=uint32_t(seq.chances.size());
        out->successors=nullptr;
        return YR_B_STOP;
    }
    const auto& roll=e->data.rolls;
    if (!roll.samples || roll.count!=seq.chances.size()) return YR_B_PASS;
    unsigned count=0;
    int group=-1;
    for (unsigned i=0;i<roll.count;++i) {
        const auto dice=roll.samples[i];
        if (!(dice>=0 && dice<=1)) return YR_B_PASS;
        if (dice>seq.chances[i]) continue;
        const auto& row=seq.thresholds[(std::min)(size_t(i),seq.thresholds.size()-1)];
        const auto pick=std::upper_bound(row.begin(),row.end(),dice)-row.begin();
        if (size_t(pick)>=row.size() || size_t(pick)>=seq.rows.size()) continue;
        auto choice=seq.rows[pick];
        if (!phase) {
            if (choice.flags!=-2) group=choice.flags;
            choice.flags=group;
        } else if (phase==2 && !choice.flags) continue;
        p.selected[count++]=choice;
    }
    if (!count) return YR_B_PASS;
    out->count=count;
    out->successors=p.selected.data();
    return YR_B_STOP;
}
} // namespace SuperPlans
