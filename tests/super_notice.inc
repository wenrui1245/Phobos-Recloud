// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto superNotice=visual[YR_B_NOTICE];
    Verify(superNotice,"super notice callback");
    YR_BEventV1 ev{sizeof(ev)};
    ev.stage=YR_B_NOTICE;ev.owner={1,22,6};ev.type_index=0;
    auto& n=ev.data.notice;n.viewer=ev.owner;
    YR_BReplyV1 reply{};
    const auto show=[&](int kind,int relation) {
        reply={sizeof(reply)};ev.kind=kind;n.relation=relation;
        return superNotice(module.user,&ev,&reply)==YR_B_SET && reply.value==1 && reply.notice;
    };
    const auto before=word(module.user);
    Verify(show(YR_B_SUPER_NOTICE,YR_B_SELF) && !reply.notice->text[0] &&
        !strcmp(reply.notice->theme,"Target") && reply.notice->duration==12,"owner music before localization");
    YR_SidebarConfigV2 view{"",nullptr,
        [](void*,uint32_t,const char*,const char*,char* p,uint32_t n)->int32_t {
            if (n) *p=0;
            return 0;
        },nullptr};
    view.localize=[](void*,const char* key)->const wchar_t* {
        return !strcmp(key,"TXT:Owner") ? L"Owner" : !strcmp(key,"TXT:Linked") ? L"Granted":nullptr;
    };
    api.configure_sidebar(state,&view);
    Verify(show(YR_B_SUPER_NOTICE,YR_B_SELF) && reply.notice->text[0]=='O' &&
        !reply.notice->eva[0],"owner activation");
    n.viewer={2,23,6};
    Verify(show(YR_B_SUPER_NOTICE,YR_B_ALLY) && !strcmp(reply.notice->eva,"Ally") &&
        reply.notice->theme[0] && !reply.notice->text[0],"ally music with separate voice");
    Verify(show(YR_B_SUPER_NOTICE,YR_B_ENEMY) && !strcmp(reply.notice->eva,"Enemy") &&
        !reply.notice->theme[0] && !reply.notice->duration,"enemy voice without music");
    Verify(!show(YR_B_LINK_NOTICE,YR_B_SELF) && !show(YR_B_LINK_NOTICE,YR_B_ALLY),"link requires actual owner");
    n.viewer=ev.owner;n.observer=1;
    Verify(!show(YR_B_LINK_NOTICE,YR_B_SELF),"observer cannot hear grant");
    n.observer=0;
    Verify(show(YR_B_LINK_NOTICE,YR_B_SELF) && !strcmp(reply.notice->eva,"Linked") &&
        reply.notice->text[0]=='G' && !reply.notice->theme[0],"successful grant only");
    n.viewer.generation=7;
    Verify(!show(YR_B_SUPER_NOTICE,YR_B_SELF),"different scenario");
    n.viewer=ev.owner;
    Verify(!show(YR_B_SUPER_NOTICE,0) && !show(YR_B_WIN,YR_B_SELF),"unknown audience and separate client options");
    view.localize=nullptr;api.configure_sidebar(state,&view);
    Verify(show(YR_B_SUPER_NOTICE,YR_B_SELF) && !reply.notice->text[0] &&
        word(module.user)==before,"rebind drops labels without affecting simulation");
}
