// SPDX-License-Identifier: GPL-3.0-or-later
// Bind declared projectile and warhead once per weapon, alongside ConfigureRuns.
// Query live slots when acquiring, so promotion and replacement need no actor cache.
void BindTargetOptions(State::TargetOptions& t,const Rules& w,int index) {
    char name[128]{};
    if (w.text("Projectile",name)==Result::Applied && Rules{w.ini,name}.flag("AU",0))
        t.underground.emplace(index,name);
    if (w.text("Warhead",name)!=Result::Applied) return;
    const Rules wh{w.ini,name};
    int allow=wh.flag("AutoTargetWalls",-1);
    if (allow<0 && t.wallMode<0) allow=wh.flag("WallAbsoluteDestroyer",0);
    if (allow>=0) t.walls.emplace(index,allow!=0);
}
int TargetOption(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) {
    const auto& t=s.targeting;
    const auto& q=e.data.order_policy;
    if (e.owner.generation && e.owner.generation!=e.actor.generation) return YR_B_PASS;
    if (e.kind==YR_B_POLICY_WALL) {
        if (unsigned(q.human)>1 || q.context< -2) return YR_B_PASS;
        if (q.context==-2) {
            // Native AI difficulty is enforced by the caller, including its
            // separate per-cell gate. Do not turn an AI veto into permission.
            if (!q.human) return YR_B_PASS;
            out.value=t.player;
        } else {
            // The host checked the wall, owner, AG and Wall flags already.
            if (!s.ops || !s.ops->asset) return YR_B_PASS;
            const int ordinal=CombatOrdinal(s,e,YR_TYPE_WEAPON,e.instance);
            if (ordinal<0) return YR_B_PASS;
            const auto it=t.walls.find(ordinal);
            const bool allowed=it!=t.walls.end() ? it->second : t.wallMode>0;
            out.value=allowed && (!q.human || t.player) ? (t.first ? 2 : 1) : 0;
        }
        return YR_B_SET;
    }
    if (t.underground.empty() || !s.ops || !s.ops->asset) return YR_B_PASS;
    const auto permits=[&](int id) {return t.underground.contains(CombatOrdinal(s,e,YR_TYPE_WEAPON,id));};
    if (e.kind==YR_B_POLICY_SCAN_BELOW) {
        if (e.instance>=0) {
            if (!permits(e.instance)) return YR_B_PASS;
            out.value=1;return YR_B_SET;
        }
        if (!s.ops->actor) return YR_B_PASS;
        const auto armed=[&](int slot) {
            YR_BActorV1 a{sizeof(a)};
            return s.ops->actor(&e.actor,slot,&a)==1 && a.struct_size>=sizeof(a) &&
                a.strength>0 && permits(a.weapon);
        };
        if (!armed(0) && !armed(1)) return YR_B_PASS;
    } else if (!e.target.registration || e.target.id<=0 || e.target.id==e.actor.id ||
               e.target.generation!=e.actor.generation || !q.projectile_name ||
               !*q.projectile_name || e.instance<0) return YR_B_PASS;
    else {
        const auto it=t.underground.find(CombatOrdinal(s,e,YR_TYPE_WEAPON,e.instance));
        if (it==t.underground.end() || _stricmp(it->second.c_str(),q.projectile_name)) return YR_B_PASS;
    }
    out.value=1;
    return YR_B_SET;
}
