// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Bullet/Hooks.DetonateLogics.cpp:525. Reuse the configuration-time
// weapon pass and the existing warhead name index. Never parse at impact.
void BindExtraWarheads(State& s,const Rules& c,int index) {
    if (!s.hitOrders.handler || !s.strikeReady) return;
    HitOrders::ExtraPlan plan;
    if (SuperPlans::list(c,"ExtraWarheads",[&](std::string_view token,unsigned) {
        char id[96]{};
        if (!Text::ParseName(token,id)) return false;
        const auto it=s.warheadIndex.find(id);
        if (it==s.warheadIndex.end() || it->second<0) return false;
        // Target eligibility must be evaluated after each earlier action.
        // Do not precompute it from the unmodified target.
        const Rules wh{c.ini,id};
        char rank[96]{};
        if (wh.flag("AffectsInvokerOnly",0) ||
            wh.real("AffectsAbovePercent",0.,0.,1.)>0. || wh.real("AffectsBelowPercent",1.,0.,1.)<1. ||
            wh.text("AffectsVeterancy",rank)!=Result::Missing) return false;
        plan.rows.push_back({it->second});
        return true;
    },YR_B_MAX_ACTIONS)!=Result::Applied) return;
    // Weighted selection and multiple probabilistic rows require draws
    // interleaved with child detonations; a single batch cannot do that.
    auto present=[&](const char* key) {
        return YRpp::Ini::Read<4096>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
            [](std::string_view){return true;})!=Result::Missing;
    };
    if (present("ExtraWarheads.RandomWeights") || present("ExtraWarheads.RandomWeights0")) return;
    const auto chance=SuperPlans::list(c,"ExtraWarheads.DetonationChances",[&](std::string_view v,unsigned i) {
        double n{};
        if (!Text::ParseReal(v,n) || !(n>=0. && n<=1.)) return false;
        if (!i) plan.chance=n;
        return true;
    });
    if (chance==Result::Invalid || (chance==Result::Applied && plan.rows.size()!=1)) return;
    int damage[YR_B_MAX_ACTIONS],full[YR_B_MAX_ACTIONS];
    unsigned nd=0,nf=0;
    if (SuperPlans::list(c,"ExtraWarheads.DamageOverrides",[&](std::string_view v,unsigned i) {
        nd=i+1;return Text::ParseInt(v,damage[i]) && damage[i]!=INT_MIN;
    },YR_B_MAX_ACTIONS)==Result::Invalid ||
        SuperPlans::list(c,"ExtraWarheads.FullDetonation",[&](std::string_view v,unsigned i) {
            nf=i+1;return Text::ParseBool(v,full[i]);
        },YR_B_MAX_ACTIONS)==Result::Invalid) return;
    const int base=nd ? 0 : c.number("Damage",0,INT_MIN,INT_MAX);
    if (base==INT_MIN) return;
    // Resolve repeat-last defaults once, bounded by the native command cap.
    for (unsigned i=0;i<plan.rows.size();++i) {
        auto& row=plan.rows[i];
        row.damage=nd ? damage[(std::min)(i,nd-1)] : base;
        row.full=!nf || full[(std::min)(i,nf-1)];
        plan.dummy|=row.full;
    }
    s.hitOrders.extras.emplace(index,std::move(plan));
}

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
    if (plan.rows.size()>YR_B_MAX_ACTIONS-n) return YR_B_PASS;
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
