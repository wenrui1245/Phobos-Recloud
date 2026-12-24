// SPDX-License-Identifier: GPL-3.0-or-later
// A reflection shares the existing hit-order listener. The host owns both
// the blast-scoped draw and copying the final action list before dispatch.
void BindReturnWarhead(const Rules& c,HitOrders::Rule& rule) {
    char name[96]{};
    if (c.text("ReturnWarhead",name)!=Result::Applied || !_stricmp(name,c.section) ||
        !_stricmp(name,"none") || !_stricmp(name,"<none>")) return;
    const Rules global{c.ini,"CombatDamage"};
    if (!c.flag("ApplyPerTargetEffectsOnDetonate",global.flag("ApplyPerTargetEffectsOnDetonate",1)) ||
        !ReadAffect(c,rule.filter)) return;
    HitOrders::Reflection a;
    a.chance=c.real("ReturnWarhead.Chance",0.,0.,1.);
    a.damage=c.number("ReturnWarhead.Damage",0,INT_MIN+1,INT_MAX);
    a.shared=!c.flag("ReturnWarhead.ApplyChancePerTarget",global.flag("ReturnWarhead.ApplyChancePerTarget",0));
    a.full=c.flag("ReturnWarhead.FullDetonation",1)!=0;
    if (!PhobosCargo::Houses(c,"ReturnWarhead.AffectsHouse",a.houses)) return;
    struct Eligibility {unsigned kinds{},terrain{};} target;
    const auto mask=ImpactOverride(c,"ReturnWarhead.AffectsTarget",target,[](Eligibility& bits,std::string_view token,unsigned) {
        const auto t=Fold(token);
        if (t=="ALL") {bits.kinds=15;bits.terrain=3;}
        else if (t=="LAND") bits.terrain|=1;
        else if (t=="WATER") bits.terrain|=2;
        else if (t=="INFANTRY") bits.kinds|=1<<YR_TECHNO_INFANTRY;
        else if (t=="BUILDINGS") bits.kinds|=1<<YR_TECHNO_BUILDING;
        else if (t=="UNITS") bits.kinds|=(1<<YR_TECHNO_UNIT)|(1<<YR_TECHNO_AIRCRAFT);
        else if (t!="NONE") return false;
        return true;
    });
    if (mask==Result::Invalid) return;
    a.kinds=target.kinds;a.terrain=target.terrain;
    if (mask==Result::Missing || (!a.kinds && a.terrain)) a.kinds=15;
    if (!a.terrain) a.terrain=3;
    a.name=name;
    rule.bounce=std::move(a);
}
enum class ReturnResult {Skip,Ready};
ReturnResult ReturnPayload(const State& s,const YR_BEventV1& e,const HitOrders::Reflection& r,int original,
                   const YR_BTargetFactsV1& facts,YR_BPayloadV1& row,HitOrders::Samples& rolls) {
    if (r.name.empty() || !e.actor.registration || !e.actor.generation || !e.owner.generation ||
        e.owner.slot<0 || e.owner.id<0 || e.actor.generation!=e.owner.generation ||
        unsigned(e.target.kind)>YR_TECHNO_BUILDING || !s.ops->actor) return ReturnResult::Skip;
    const auto& p=e.data.trigger_plan;
    if (facts.struct_size<sizeof(facts) || facts.owner.slot!=p.victim_owner.slot) return ReturnResult::Skip;
    auto& ops=*s.ops;
    const int wh=ops.asset(e.actor.generation,YR_TYPE_WARHEAD,r.name.c_str(),-1);
    if (wh<0 || wh==original) return ReturnResult::Skip;
    int projectile=0;
    if (r.full) {
        projectile=ops.asset(e.actor.generation,YR_TYPE_BULLET,"<none>",-1);
        if (projectile<0) return ReturnResult::Skip;
    }
    YR_BActorStateV1 source{};
    auto& a=source.launcher.base;
    a.struct_size=sizeof(source);
    if (ops.actor(&e.actor,-1,&a)!=1 || a.struct_size<sizeof(source) || !source.active || source.limbo ||
        source.sinking || a.strength<=0 || a.owner.slot!=e.owner.slot || a.owner.id!=e.owner.id ||
        a.owner.generation!=e.owner.generation || !StraightPath::valid(a.position)) return ReturnResult::Skip;
    if (!rolls.hit(e,false,r.shared,r.chance) ||
        !(r.kinds&(1u<<e.target.kind))) return ReturnResult::Skip;
    const unsigned house=e.owner.id==p.victim_owner.id ? 1u : facts.allied ? 2u : 4u;
    if (!(r.houses&house)) {
        YR_OwnerInfoV1 owner{};
        if (!(r.houses&8) || house==1 || !s.reader ||
            s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) ||
            !s.reader->read_owner || s.reader->read_owner(&e.target,&owner)!=YR_TECHNO_OK ||
            !(owner.flags&YR_OWNER_NEUTRAL_ID)) return ReturnResult::Skip;
    }
    if (r.terrain!=3) {
        YR_BSurfaceV1 tile{sizeof(tile)};
        if (!ops.surface || ops.surface(e.target.generation,e.position,&tile)!=1 ||
            tile.struct_size<sizeof(tile) || !(r.terrain&(tile.water ? 2 : 1))) return ReturnResult::Skip;
    }
    row={sizeof(row)};
    row.action=r.full ? YR_B_FULL_WARHEAD : YR_B_DIRECT;
    row.index=wh;row.distance=projectile;row.damage=r.damage;
    row.source=e.target;row.owner=p.victim_owner;row.target=e.actor;row.position=a.position;
    return ReturnResult::Ready;
}
