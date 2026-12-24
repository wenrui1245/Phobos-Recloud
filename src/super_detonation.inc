// SPDX-License-Identifier: GPL-3.0-or-later
// Mix SWType/FireSuperWeapon.cpp ApplyDetonation. Parse on the existing
// super catalog pass. Asset() resolves names through the host's index.
void BindSuperDetonation(HitOrders& h,const Rules& c,int slot) {
    if (!h.handler) return;
    char name[96]{};
    auto named=[&](const char* key) {
        const auto result=c.text(key,name);
        return result==Result::Applied && (!_stricmp(name,"none") || !_stricmp(name,"<none>"))
            ? Result::Missing : result;
    };
    const auto weapon=named("Detonate.Weapon");
    if (weapon==Result::Invalid) return;
    const bool fire=weapon==Result::Applied;
    if (!fire && named("Detonate.Warhead")!=Result::Applied) return;
    int damage=0;
    auto readDamage=[&](const Rules& section,const char* key) {
        return YRpp::Ini::Read<80>(section.ini,section.section,key,YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v) {
                int n{};
                if (!Text::ParseInt(v,n) || n==INT_MIN) return false;
                damage=n;return true;
            });
    };
    const auto overrideDamage=readDamage(c,"Detonate.Damage");
    if (overrideDamage==Result::Invalid || (overrideDamage==Result::Missing && fire &&
        readDamage(Rules{c.ini,name},"Damage")==Result::Invalid)) return;
    uint32_t action=fire ? YR_B_FULL_WEAPON :
        (c.flag("Detonate.Warhead.Full",1) ? YR_B_FULL_WARHEAD : YR_B_SPLASH);
    if (c.flag("Detonate.AtFirer",0)) action|=YR_B_AT_PROVIDER;
    h.detonations.emplace(slot,HitOrders::Detonation{name,damage,action});
}
int32_t AfterSuper(State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    auto& h=s.hitOrders;
    if (!s.strikeReady || h.detonations.empty() || !s.ops || !s.ops->asset ||
        !e.owner.generation || e.owner.id<0 || e.owner.slot<0 || e.instance<=0 || e.type_index<0)
        return YR_B_PASS;
    // SuperPlan passes the heap slot, not the live SuperClass ID.
    const auto it=h.detonations.find(e.type_index);
    if (it==h.detonations.end()) return YR_B_PASS;
    const auto& r=it->second;
    const auto mode=r.action&~uint32_t(YR_B_AT_PROVIDER);
    auto& a=h.actions[0];
    a={sizeof(a),r.action};
    a.index=s.ops->asset(e.owner.generation,mode==YR_B_FULL_WEAPON ? YR_TYPE_WEAPON : YR_TYPE_WARHEAD,
        r.name.c_str(),-1);
    if (a.index<0) return YR_B_PASS;
    if (mode==YR_B_FULL_WARHEAD) {
        // Mix uses its default <none> projectile. Do not manufacture a
        // catalog entry or substitute an unrelated bullet when absent.
        a.distance=s.ops->asset(e.owner.generation,YR_TYPE_BULLET,"<none>",-1);
        if (a.distance<0) return YR_B_PASS;
    }
    // The host binds the provider/owner and validates the point on commit.
    a.damage=r.damage;
    out.count=1;out.actions=&a;return YR_B_SET;
}
