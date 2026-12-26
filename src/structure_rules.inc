// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Hooks.TargetEvaluation 272 and Techno/Hooks 2520.
// Stance and attack-move are early grants. Exempt buildings skip both
// and still run the independent weapon / human / AI policy.
// Only mark existing aggressive types. A closed carrier must not
// turn a LIMBO snapshot into an ordinary on-map unit.
constexpr int OpenStanceCarrier=8,HiddenStanceRider=16;
void BindStructure(State& s,const Rules& c,const Rules& general,int kind,int index) {
    auto& p=s.structures;
    if (!p.bound) {
        p.human=general.flag("AutoTarget.NoThreatBuildings",-1);
        p.ai=general.flag("AutoTargetAI.NoThreatBuildings",-1);
        p.moving=general.flag("AttackMove.Aggressive",0);
        p.bound=true;
    }
    const auto key=uint64_t(index)*4+kind;
    p.types.erase(key);
    unsigned bits=0;
    if (c.flag("AggressiveStance",0)) bits|=1;
    if (kind!=YR_TECHNO_BUILDING && c.flag("OpenTopped",0)) bits|=OpenStanceCarrier;
    if (kind!=YR_TECHNO_BUILDING && c.flag("AttackMove.Aggressive",p.moving)) bits|=2;
    if (kind==YR_TECHNO_BUILDING && c.flag("AggressiveStance.Exempt",0)) bits|=4;
    if (bits) p.types.emplace(key,bits);
}
int StructureType(const State& s,const YR_TechnoRefV1& actor,const YR_BHouseV1* riderOwner=nullptr) {
    if (!actor.registration || unsigned(actor.kind)>YR_TECHNO_BUILDING) return -1;
    YR_TechnoSnapshotV1 info{};
    const int status=s.reader->read(&actor,YR_TECHNO_ANY_TYPE,&info);
    if (info.type_index<0 || info.strength<=0) return -1;
    if (status==YR_TECHNO_LIMBO && (info.flags&YR_TECHNO_IN_LIMBO) && riderOwner &&
        actor.kind!=YR_TECHNO_BUILDING && riderOwner->generation==actor.generation &&
        riderOwner->slot>=0 && riderOwner->id>0 && riderOwner->id==info.owner_id)
        return HiddenStanceRider;
    if (status!=YR_TECHNO_OK || (info.flags&YR_TECHNO_IN_LIMBO)) return -1;
    const auto& types=s.structures.types;
    const auto it=types.find(uint64_t(info.type_index)*4+actor.kind);
    int bits=it==types.end() ? 0 : int(it->second);
    const int stance=s.stance.api && s.stance.api->read ? s.stance.api->read(&actor):-1;
    if (stance>=0 && (stance&4)) bits=(bits&~1)|(stance&1);
    return bits;
}
int32_t __cdecl StructureDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_AUTO_STRUCTURE || e->target.kind!=YR_TECHNO_BUILDING ||
        !e->actor.generation || e->actor.generation!=e->target.generation ||
        e->actor.id<=0 || e->target.id<=0 || e->actor.id==e->target.id || unsigned(e->instance)>1 ||
        (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto& p=s.structures;
    if (!p.bound || !s.reader || !s.reader->read || (!s.stance.api && p.types.empty() && p.weapon.empty() && p.human<0 && p.ai<0))
        return YR_B_PASS;
    const int own=StructureType(s,e->actor,e->instance ? &e->owner : nullptr);
    const int target=StructureType(s,e->target);
    if (own<0 || target<0) return YR_B_PASS;
    if (own==HiddenStanceRider) {
        // Boarding takes the rider off the map. Inspect only its current
        // transport link and a live carrier. Never grant from rider flags.
        if (p.types.empty() || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_link)+
            sizeof(s.reader->read_link) || !s.reader->read_link) return YR_B_PASS;
        YR_ActorLinkV1 link{};
        if (s.reader->read_link(&e->actor,YR_LINK_TRANSPORTER,&link)!=YR_TECHNO_OK ||
            link.present!=1 || link.ref.generation!=e->actor.generation || link.ref.id<=0 ||
            link.ref.id==e->actor.id || link.ref.id==e->target.id) return YR_B_PASS;
        const int carrier=StructureType(s,link.ref);
        if (carrier<0 || !(carrier&OpenStanceCarrier) || !(carrier&1)) return YR_B_PASS;
        if (!(target&4)) {out->value=1;return YR_B_SET;}
    } else if (!(target&4)) {
        bool aggressive=(own&1)!=0;
        if (e->actor.kind!=YR_TECHNO_BUILDING) {
            // Resolve the actual transport chain at selection, never cache
            // a boarding relationship across a transfer or restore.
            auto subject=e->actor;
            for (int depth=0;;++depth) {
                if (depth==32 || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_link)+
                    sizeof(s.reader->read_link) || !s.reader->read_link) {aggressive=false;break;}
                YR_ActorLinkV1 link{};
                if (s.reader->read_link(&subject,YR_LINK_TRANSPORTER,&link)!=YR_TECHNO_OK) {
                    aggressive=false;break;
                }
                if (!link.present) {
                    if (s.reader->read_link(&subject,YR_LINK_ATTACHMENT_PARENT,&link)!=YR_TECHNO_OK) break;
                }
                if (!link.present) break;
                if (link.ref.generation!=subject.generation || link.ref.id==subject.id) return YR_B_PASS;
                int parent=StructureType(s,link.ref);
                if (parent<0) return YR_B_PASS;
                aggressive=(parent&1)!=0;
                subject=link.ref;
            }
        }
        if (!aggressive && (own&2) && s.ops &&
            s.ops->struct_size>=offsetof(YR_BOperationsV1,tactics)+sizeof(s.ops->tactics) && s.ops->tactics) {
            YR_BRouteFactsV1 route{};
            auto& q=route.base.detail.base;
            q.struct_size=sizeof(route);
            aggressive=s.ops->tactics(&e->actor,nullptr,0,-1,&q)==1 &&
                q.struct_size>=sizeof(route) && q.unit_id==e->actor.id && route.attack_move==1;
        }
        if (aggressive) {out->value=1;return YR_B_SET;}
    }
    int value=e->instance ? p.human : p.ai;
    if (e->type_index>=0 && !p.weapon.empty()) {
        if (!s.runs.ready || !s.ops || !s.ops->asset) return YR_B_PASS;
        const int weapon=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->type_index);
        if (weapon<0) return YR_B_PASS;
        const auto found=p.weapon.find(weapon);
        if (found!=p.weapon.end()) value=found->second;
    }
    if (value<0) return YR_B_PASS;
    out->value=value;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
