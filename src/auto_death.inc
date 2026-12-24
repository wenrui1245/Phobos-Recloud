// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Body.Update.cpp:168, House/Hooks.cpp:235. No live object,
// owner, timer or command is retained. Only the host commits removals.
namespace AutoDeath {
struct Policy {
    unsigned delay{};
    int action{};
    bool ammo{},limbo{},fromHuman{},fromComputer{},ignoreExit{};
};
struct Less {
    using is_transparent=void;
    bool operator()(const std::string& a,const std::string& b) const noexcept { return _stricmp(a.c_str(),b.c_str())<0; }
    bool operator()(const char* a,const std::string& b) const noexcept { return _stricmp(a,b.c_str())<0; }
    bool operator()(const std::string& a,const char* b) const noexcept { return _stricmp(a.c_str(),b)<0; }
};
std::map<std::string,Policy,Less> types;

bool configure(const Rules& c,YR_DeathPlanV1& plan) {
    if (auto old=types.find(c.section);old!=types.end()) types.erase(old);
    char word[32]{};
    if (c.text("AutoDeath.Behavior",word)!=Result::Applied) return false;
    Policy p;
    if (!_stricmp(word,"Kill")) p.action=1;
    else if (!_stricmp(word,"Vanish")) p.action=2;
    else if (!_stricmp(word,"Sell")) p.action=3;
    else return false;
    // First owner test per type/frame is shared in Mix. V1 has no owner
    // key and only self counts. Defer the whole rule, never mix verdicts.
    // Explicit defaults, including a map clearing a rules value, have no
    // owner dependency. Malformed values or an actual condition still
    // require the host's complete policy (zero is a real money limit).
    const auto unsupported=[&](const char* key,bool money=false) {
        char value[80]{};
        const auto status=c.text(key,value);
        if (status==Result::Missing) return false;
        if (status!=Result::Applied) return true;
        if (!money) return _stricmp(value,"none")!=0 && _stricmp(value,"<none>")!=0;
        int32_t bound{};
        return !PhobosRules::Text::ParseInt(value,bound) || bound!=-1;
    };
    if (unsupported("AutoDeath.PlayerPowerState") || unsupported("AutoDeath.PlayerMoney.Min",true) ||
        unsupported("AutoDeath.PlayerMoney.Max",true) || unsupported("AutoDeath.TechnosExist") ||
        unsupported("AutoDeath.TechnosDontExist")) return false;
    // A single ID needs no random draw. Lists must stay with the host,
    // including lists where one of the IDs might not resolve.
    const auto art=c.text("AutoDeath.VanishAnimation",plan.vanish_animation);
    if (art!=Result::Missing && (art!=Result::Applied ||
        std::strpbrk(plan.vanish_animation,",; \t\r\n"))) return false;
    if (art==Result::Applied && (!_stricmp(plan.vanish_animation,"none") ||
        !_stricmp(plan.vanish_animation,"<none>"))) plan.vanish_animation[0]=0;
    const Rules global{c.ini,"CombatDamage"};
    const bool both=c.flag("AutoDeath.OnOwnerChange",0)!=0;
    p.fromHuman=c.flag("AutoDeath.OnOwnerChange.HumanToComputer",both)!=0;
    p.fromComputer=c.flag("AutoDeath.OnOwnerChange.ComputerToHuman",both)!=0;
    p.ignoreExit=c.flag("AutoDeath.OnOwnerChange.IgnoreRevertOnExit",
        global.flag("AutoDeath.OnOwnerChange.IgnoreRevertOnExit",0))!=0;
    p.limbo=c.flag("AutoDeath.AllowLimboed",global.flag("AutoDeath.AllowLimboed",1))!=0;
    p.ammo=c.flag("AutoDeath.OnAmmoDepletion",0)!=0;
    p.delay=c.number("AutoDeath.AfterDelay",0,0,INT_MAX);
    if (!p.ammo && !p.delay && !p.fromHuman && !p.fromComputer) return false;
    types.emplace(c.section,p);
    plan.enabled=1;
    plan.limbo=p.limbo;
    return true;
}
int decide(const YR_UnitFactsV1& in,YR_UnitChoiceV1& out) noexcept {
    if (!in.type || !*in.type || in.actor<0 || in.frame<0) return 0;
    const auto it=types.find(in.type);
    if (it==types.end()) return 0;
    const auto& p=it->second;
    const auto& f=in.data.death;
    if ((f.hidden|f.pending|f.human|f.next_human|f.passenger|f.restoring)>1) return 0;
    if (in.operation==YR_DECIDE_OWNER) {
        const bool skip=(p.ignoreExit && f.restoring) || (!p.limbo && f.passenger && !f.restoring);
        const bool change=(p.fromHuman && p.fromComputer) ||
            (f.human!=f.next_human && (f.human ? p.fromHuman : p.fromComputer));
        // OWNER=2 cancels a queued owner change only. A timed policy
        // cannot recover its original start from the legacy -2 sentinel.
        if (skip && f.pending && p.delay) return 0;
        out.value=skip ? (f.pending ? 2 : 0) : int(change);
    } else {
        const bool due=f.pending || (p.ammo && f.capacity>0 && f.ammo<=0) ||
            (p.delay && f.elapsed>=p.delay);
        out.value=due && (!f.hidden || p.limbo) ? p.action : 0;
    }
    return 1;
}
}
