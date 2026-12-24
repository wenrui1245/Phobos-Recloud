// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_READY_VOICE;e.actor={19,66,45,YR_TECHNO_UNIT};e.type_index=45;e.owner={1,23,19};
    YR_BReplyV1 out{sizeof(out)};
    int global=0;
    YR_SidebarConfigV2 sounds{"",&global,[](void* ctx,uint32_t layer,const char* section,const char* key,
                                         char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_RULES) return 0;
        const char* v="";
        if (!strcmp(section,"AudioVisual") && !strcmp(key,"IsVoiceCreatedGlobal"))
            v=*static_cast<int*>(ctx) ? "yes" : "no";
        if (!strcmp(section,"NewUnit") && !strcmp(key,"VoiceCreated")) v="Mill";
        if (!strcmp(section,"BadVoice") && !strcmp(key,"VoiceCreated")) v="missing";
        return std::snprintf(buf,cap,"%s",v);
    },nullptr};
    auto play=[&]{return createdVoice(module.user,&e,&out)==YR_B_SET ? out.value : -2;};
    auto bind=[&](const char* id){module.configure(module.user,&sounds,YR_TECHNO_UNIT,45,id);};
    Verify(createdVoice && play()==-2,"voice not configured");
    bind("NewUnit");Verify(play()==0,"positional sound ordinal zero");
    bind("BadVoice");Verify(play()==-2,"missing local sound keeps EVA");
    module.configure(module.user,nullptr,0,0,nullptr);
    global=1;bind("NewUnit");
    Verify(play()==65536,"queue global voice");
    e.actor.id=0;Verify(play()==-2,"released creator cannot suppress EVA");
    e.actor.id=45;e.owner.id=0;Verify(play()==-2,"invalid factory owner cannot suppress EVA");
    e.owner.id=23;e.actor.registration=0;Verify(play()==-2,"unregistered factory unit keeps native voice");
    e.actor.registration=66;
    bind("BadVoice");Verify(play()==-1,"global mode suppresses native EVA without a replacement");
    bind("NewUnit");Verify(play()==65536,"same-generation ready voice rebind");

    e.actor.kind=YR_TECHNO_INFANTRY;Verify(play()==-1,"no cross-kind voice, global suppresses EVA");
    e.actor.kind=YR_TECHNO_UNIT;e.owner.generation++;
    Verify(play()==-2,"stale voice owner");
    --e.owner.generation;
    module.configure(module.user,nullptr,0,0,nullptr);
    Verify(play()==-2 && !word(module.user),"voice cleared, no simulation writes");
}
