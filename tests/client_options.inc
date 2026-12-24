// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 e{sizeof(e)};
    YR_BReplyV1 r{sizeof(r)};
    e.stage=YR_B_NOTICE;
    e.kind=YR_B_WIN;
    e.owner={1,22,33};
    e.type_index=1;
    e.data.notice={e.owner,YR_B_SELF,1,0,0,"country"};
    const auto send=[&] {r={sizeof(r)};return visual[YR_B_NOTICE](module.user,&e,&r);};
    Verify(visual[YR_B_NOTICE] && send()==YR_B_SET && r.value==1 && r.notice &&
        !strcmp(r.notice->theme,"March") && !r.notice->duration,"win side track");
    e.kind=YR_B_LOSS;
    Verify(send()==YR_B_PASS,"unset defeat theme");
    e.type_index=e.data.notice.side=2;
    Verify(send()==YR_B_SET && !strcmp(r.notice->theme,"End"),"layered side mapping");
    e.data.notice.viewer.generation++;
    Verify(send()==YR_B_PASS,"stale listener");
    e.data.notice.viewer=e.owner;e.data.notice.observer=1;
    Verify(send()==YR_B_PASS,"observer excluded");
    e.kind=YR_B_FRAME_NOTICE;e.data.notice.fps=10;e.data.notice.threshold=11;
    Verify(send()==YR_B_SET && r.value==4,"low fps period");
    e.data.notice.fps=11;
    Verify(send()==YR_B_PASS,"threshold exclusive");
    e.stage=YR_B_UI_OPTION;e.kind=YR_B_UI_TIMER_BLINK;e.instance=6;e.original=5;
    Verify(ui(module.user,&e,&r)==YR_B_SET && r.value==3,"timer paired scheme");
    e.instance=8;
    Verify(ui(module.user,&e,&r)==YR_B_PASS,"foreign palette count");
}
