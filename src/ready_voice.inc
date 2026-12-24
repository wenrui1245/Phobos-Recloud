// SPDX-License-Identifier: GPL-3.0-or-later
// Shared with grinding. The public catalog provides no reverse query
// during binding. Index it once, on the first named sound in this ruleset.
int NamedSound(State& s,const char* sound) {
    if (!s.api->catalog || !*sound || !_stricmp(sound,"none") || !_stricmp(sound,"<none>")) return -1;
    IndexEffectSounds(s);
    const auto it=s.grinderSounds.find(sound);
    return it==s.grinderSounds.end() ? -1 : it->second;
}
void BindReadyVoice(State& s,const Rules& c,uint64_t key) {
    if (!s.voiceConfigured) {
        s.globalVoice=Rules{c.ini,"AudioVisual"}.flag("IsVoiceCreatedGlobal",0)!=0;
        s.voiceConfigured=true;
    }
    s.createdSounds.erase(key);
    char name[96]{};
    if (c.text("VoiceCreated",name)!=Result::Applied || !s.readyVoice) return;
    const int id=NamedSound(s,name);
    if (unsigned(id)<=65535) s.createdSounds.emplace(key,id);
}
// Mix House/Hooks.UnitFromFactory.cpp. Host gates the actual owner,
// queues a global voice, or plays a positional sound and keeps UnitReady.
int32_t __cdecl ReadyVoice(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_READY_VOICE || !e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
        e->owner.generation!=e->actor.generation || e->owner.id<=0 || e->owner.slot<0 ||
        e->type_index<0 || unsigned(e->actor.kind)>YR_TECHNO_AIRCRAFT) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.readyVoice || !s.voiceConfigured) return YR_B_PASS;
    const auto it=s.createdSounds.find(uint64_t(e->type_index)*4+e->actor.kind);
    if (it==s.createdSounds.end()) {
        if (!s.globalVoice) return YR_B_PASS;
        out->value=-1;
    } else out->value=it->second+(s.globalVoice ? 65536 : 0);
    return YR_B_SET;
}
