// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Hooks.ReceiveDamage.cpp:117-170. The host calls PREVIEW
// before mitigation for a locally owned victim. Never subscribe to both
// timings. Local cooldowns do not enter the simulation digest.
void AlertVoices(State::AlertPolicy& p,const Rules& c) {
    p.feedback=c.flag("CombatAlert.UseFeedbackVoice",p.feedback)!=0;
    p.attack=c.flag("CombatAlert.UseAttackVoice",p.attack)!=0;
    p.eva=c.flag("CombatAlert.UseEVA",p.eva)!=0;
}
void AlertDefaults(State::Alerts& a,const Rules& c) {
    a={};
    a.enabled=c.flag("CombatAlert",0)!=0;
    if (!a.enabled) return;
    a.interval=c.number("CombatAlert.Interval",150,0,INT_MAX);
    a.ignoreBuildings=c.flag("CombatAlert.IgnoreBuilding",1)!=0;
    a.ignoreScreen=c.flag("CombatAlert.SuppressIfInScreen",1)!=0;
    a.ignoreAllies=c.flag("CombatAlert.SuppressIfAllyDamage",1)!=0;
    a.voice=c.flag("CombatAlert.MakeAVoice",1)!=0;
    a.defaults.enabled=c.flag("CombatAlert.Default",-1);
    AlertVoices(a.defaults,c);
}
void AlertType(State::Alerts& a,const Rules& c,uint64_t key,bool subscribed) {
    a.types.erase(key);
    auto p=a.defaults;
    p.enabled=c.flag("CombatAlert",p.enabled);
    p.vehicle=c.flag("CombatAlert.NotBuilding",-1);
    AlertVoices(p,c);
    char name[64]{};
    if (c.text("CombatAlert.EVA",name)==Result::Applied && subscribed) {
        if (!_stricmp(name,"none") || !_stricmp(name,"<none>")) p.eva=false;
        else p.name=name;
    }
    if (subscribed && p!=a.defaults) a.types.emplace(key,std::move(p));
}
int32_t __cdecl CombatAlert(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_ALERT_PREVIEW || !e->actor.registration || !e->actor.generation ||
        e->actor.id<=0 || e->instance!=e->actor.id || e->owner.generation!=e->actor.generation ||
        unsigned(e->owner.slot)>=32 || e->owner.id<=0 || e->tick<0 || e->type_index<0 ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& a=s.alerts;
    const auto& hit=e->data.alert;
    if (!s.alertPreview || !s.strikeReady || !a.enabled || hit.damage<=0 || hit.in_playfield!=1 ||
        (hit.building!=int(e->actor.kind==YR_TECHNO_BUILDING)) || hit.warhead<0 ||
        (a.ignoreAllies && hit.allied) || (a.ignoreScreen && hit.onscreen)) return YR_B_PASS;
    auto& last=a.last[e->owner.slot];
    if (last.generation==e->owner.generation && last.id==e->owner.id && last.tick>=0 &&
        e->tick>=last.tick && e->tick-last.tick<a.interval) return YR_B_PASS;
    const int wh=CombatOrdinal(s,*e,YR_TYPE_WARHEAD,hit.warhead);
    if (wh<0) return YR_B_PASS;
    const auto suppressed=a.suppression.find(wh);
    if (suppressed==a.suppression.end() ? !hit.malicious : suppressed->second) return YR_B_PASS;
    const auto type=a.types.find(uint64_t(e->type_index)*4+e->actor.kind);
    const auto& p=type==a.types.end() ? a.defaults : type->second;
    if (p.enabled<0 ? (hit.insignificant || hit.spawned) : !p.enabled) return YR_B_PASS;
    if (a.ignoreBuildings && hit.building && (p.vehicle<0 ? e->kind!=1 : !p.vehicle)) return YR_B_PASS;
    out->value=YR_B_ALERT_RADAR;
    if (a.voice) {
        const int sound=p.feedback && hit.feedback>=0 ? hit.feedback : p.attack ? hit.attack : -1;
        if (sound>=0) {
            out->value|=YR_B_ALERT_SOUND;
            out->dx=sound;
        } else if (p.eva) {
            out->value|=YR_B_ALERT_EVA;
            out->palette_file=p.name.empty() ? "EVA_UnitsInCombat" : p.name.c_str();
        }
    }
    last={e->owner.generation,e->owner.id,e->tick};
    return YR_B_SET;
}
