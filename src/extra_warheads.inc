// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Bullet/Hooks.DetonateLogics.cpp:525. Bind immutable row programs once;
// the optional host stage draws and checks the live target between children.
void BindExtraWarheads(State& s,const Rules& c,int index) {
    if (!s.hitOrders.handler || !s.strikeReady) return;
    HitOrders::ExtraPlan plan;
    if (SuperPlans::list(c,"ExtraWarheads",[&](std::string_view token,unsigned) {
        char id[96]{};
        if (!Text::ParseName(token,id)) return false;
        const auto found=s.warheadIndex.find(id);
        if (found==s.warheadIndex.end() || found->second<0) return true;
        HitOrders::Extra row{found->second};
        if (!ReadAffect(Rules{c.ini,id},row.filter)) return false;
        plan.advanced|=row.filter.invoker || row.filter.above>0 || row.filter.below<1 || row.filter.ranks!=7;
        plan.rows.push_back(row);return true;
    })!=Result::Applied || plan.rows.empty()) return;
    std::vector<double> chances;
    const auto chanceResult=SuperPlans::list(c,"ExtraWarheads.DetonationChances",[&](std::string_view v,unsigned) {
        double n{};if (!Text::ParseReal(v,n) || !std::isfinite(n) || n<0 || n>1) return false;
        chances.push_back(n);return true;
    });
    if (chanceResult==Result::Invalid) return;
    if (SuperPlans::list(c,"ExtraWarheads.RollChances",[&](std::string_view v,unsigned) {
        double n{};if (!Text::ParseReal(v,n) || !std::isfinite(n) || n<0 || n>1) return false;
        plan.rolls.push_back(n);return true;
    })==Result::Invalid) return;
    std::vector<std::vector<uint32_t>> weights;
    // WeaponType/Body.cpp: each INI layer appends its contiguous numbered
    // rows. An unnumbered value replaces row zero of the merged table.
    for (uint32_t layer:{YR_INI_RULES,YR_INI_MAP}) {
        const auto weightList=[&](const char* key,std::vector<uint32_t>& row) {
            return SuperPlans::list(c,key,[&](std::string_view v,unsigned) {
                int n{};if (!Text::ParseInt(v,n) || n<0) return false;
                row.push_back(uint32_t(n));return true;
            },YR_B_LIST_LIMIT,layer);
        };
        for (unsigned i=0;weights.size()<YR_B_LIST_LIMIT;++i) {
            char key[64]{};std::snprintf(key,sizeof(key),"ExtraWarheads.RandomWeights%u",i);
            std::vector<uint32_t> row;
            const auto result=weightList(key,row);
            if (result==Result::Invalid) return;
            if (result!=Result::Applied || row.empty()) break;
            weights.push_back(std::move(row));
        }
        std::vector<uint32_t> first;
        const auto firstResult=weightList("ExtraWarheads.RandomWeights",first);
        if (firstResult==Result::Invalid) return;
        if (firstResult==Result::Applied && !first.empty()) {
            if (weights.empty()) weights.push_back(std::move(first));else weights[0]=std::move(first);
        }
    }
    for (auto& row:weights) {
        // ChooseOneWeighted includes surplus outcomes in the denominator.
        float sum=0.;
        for (const auto weight:row) sum+=float(weight);
        plan.totals.push_back(sum);
        row.resize(plan.rows.size(),0);
        plan.weights.insert(plan.weights.end(),row.begin(),row.end());
    }
    plan.advanced|=!weights.empty() || (chanceResult==Result::Applied && plan.rows.size()!=1);
    std::vector<int> damage,full;
    unsigned nd=0,nf=0;
    if (SuperPlans::list(c,"ExtraWarheads.DamageOverrides",[&](std::string_view v,unsigned i) {
        damage.emplace_back();nd=i+1;return Text::ParseInt(v,damage[i]) && damage[i]!=INT_MIN;
    })==Result::Invalid ||
        SuperPlans::list(c,"ExtraWarheads.FullDetonation",[&](std::string_view v,unsigned i) {
            full.emplace_back();nf=i+1;return Text::ParseBool(v,full[i]);
        })==Result::Invalid) return;
    const int base=nd ? 0 : c.number("Damage",0,INT_MIN,INT_MAX);
    if (base==INT_MIN) return;
    for (unsigned i=0;i<plan.rows.size();++i) {
        auto& row=plan.rows[i];row.damage=nd ? damage[(std::min)(i,nd-1)] : base;
        row.full=!nf || full[(std::min)(i,nf-1)];plan.dummy|=row.full;
        const double chance=chances.empty() ? -1. : chances[(std::min)(size_t(i),chances.size()-1)];
        plan.entries.push_back({row.index,row.damage,int(row.full),chance});
    }
    plan.chance=plan.entries.size()==1 ? plan.entries[0].chance : -1.;
    if (!s.hitOrders.extraStage) s.hitOrders.room(YR_B_LIST_LIMIT+plan.rows.size());
    s.hitOrders.extras.insert_or_assign(index,std::move(plan));
}
int32_t __cdecl ExtraWarheadProgram(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_EXTRA_WARHEADS || unsigned(e->kind)>1) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);auto& book=s.hitOrders;
    const auto& q=e->data.trigger_plan;
    if (!book.extraStage || !s.runs.ready || q.weapon<0 || !s.ops || !s.ops->asset) return YR_B_PASS;
    const auto found=book.extras.find(CombatOrdinal(s,*e,YR_TYPE_WEAPON,q.weapon));
    if (found==book.extras.end()) return YR_B_PASS;
    auto& plan=found->second;
    if (e->kind==1) {
        if (unsigned(q.distance)>=plan.rows.size()) return YR_B_PASS;
        bool allow=true;
        if (e->target.registration) {
            const auto& f=plan.rows[q.distance].filter;
            YR_BActorStateV1 target{};auto& base=target.launcher.base;base.struct_size=sizeof(target);
            allow=s.ops->actor && s.ops->actor(&e->target,-1,&base)==1 && base.struct_size>=sizeof(target) &&
                target.active && !target.limbo && base.strength>0 && target.maximum>0 && unsigned(target.rank)<=2;
            if (allow) {
                const double hp=double(base.strength)/target.maximum;
                allow=hp>f.above && hp<=f.below && (f.ranks&(1<<target.rank)) &&
                    !(f.invoker && (!e->actor.registration ? f.ignore :
                    ((e->actor.id==e->target.id && e->actor.registration==e->target.registration)==f.reverse)));
            }
        }
        out->value=allow;return YR_B_SET;
    }
    const int dummy=plan.dummy ? s.ops->asset(e->owner.generation,YR_TYPE_BULLET,"<none>",-1) : 0;
    if (dummy<0 || plan.entries.empty()) return YR_B_PASS;
    plan.view={{sizeof(plan.view),unsigned(plan.entries.size()),
        unsigned(plan.weights.size()/plan.entries.size()),unsigned(plan.rolls.size()),
        plan.entries.data(),plan.weights.data(),plan.rolls.data(),dummy},plan.totals.data()};
    out->vz=YR_B_WIDE;out->value=1;out->extra_warheads=&plan.view.base;return YR_B_SET;
} catch (...) {return YR_B_PASS;}

int32_t AppendExtraWarheads(State& s,const YR_BEventV1& e,YR_BReplyV1& out,unsigned& n) {
    auto& h=s.hitOrders;
    const auto& p=e.data.trigger_plan;
    if (!s.runs.ready || h.extras.empty() || e.instance<=0 || e.type_index<0 ||
        p.weapon<0 || !e.owner.generation || e.owner.id<0 || e.owner.slot<0 ||
        (e.actor.registration && e.actor.generation!=e.owner.generation) ||
        (e.target.registration && e.target.generation!=e.owner.generation)) return YR_B_PASS;
    const auto it=h.extras.find(CombatOrdinal(s,e,YR_TYPE_WEAPON,p.weapon));
    if (it==h.extras.end()) return YR_B_PASS;
    const auto& plan=it->second;
    if (h.extraStage || plan.advanced) return YR_B_PASS;
    if (plan.rows.size()>h.actions.size()-n) return YR_B_PASS;
    const int dummy=plan.dummy ? s.ops->asset(e.owner.generation,YR_TYPE_BULLET,"<none>",-1) : 0;
    if (dummy<0) return YR_B_PASS;
    if (plan.chance>=0.) {
        if (n) return YR_B_PASS; // preserve earlier super commands and their RNG
        if (e.current!=YR_B_ROLLS_READY) {
            out.value=YR_B_REQUEST_ROLLS;out.count=1;out.actions=nullptr;out.dx=0;
            return YR_B_STOP;
        }
        if (p.count!=1 || !p.samples || !(p.samples[0]>=0. && p.samples[0]<=plan.chance)) return YR_B_PASS;
    } else if (e.current==YR_B_ROLLS_READY) return YR_B_PASS;
    // The host copies this bounded batch, revalidating live handles before
    // every action. Preserve duplicate warheads and the original impact.
    for (const auto& row:plan.rows) {
        auto& a=h.actions[n++];
        a={sizeof(a),uint32_t(row.full ? YR_B_FULL_WARHEAD : YR_B_SPLASH)};
        a.index=row.index;a.damage=row.damage;a.distance=row.full ? dummy : 0;
        a.source=e.actor;a.target=e.target;a.owner=e.owner;a.position=e.position;
    }
    return YR_B_SET;
}
