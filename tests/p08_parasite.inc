// SPDX-License-Identifier: GPL-3.0-or-later
{
    parasiteCount=0;
    const auto length=actions.struct_size;
    actions.struct_size=offsetof(YR_ActionsV1,parasite);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,27,"SQD");
    actions.struct_size=length;
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,27,"SQD");
    Verify(!parasiteCount,"no parasite binding through short actions or buildings");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,27,"SQD");
    Verify(parasiteCount==2 && parasiteRows[0].warhead==0 && parasiteRows[0].system==0 &&
        parasiteRows[0].grapple==1 && parasiteRows[0].cull==(YR_CULL_UNIT|YR_CULL_AIRCRAFT),
        "secondary and elite duplicate, zero ID, inherited grapple and map particle override");
    Verify(parasiteRows[1].warhead==2 && parasiteRows[1].cull==0 &&
        parasiteRows[1].system==YR_PARASITE_OFF && parasiteRows[1].grapple==YR_PARASITE_OFF,
        "elite override, no forced hit and both visuals disabled");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,28,"LEECH");
    Verify(parasiteCount==3 && parasiteRows[2].warhead==3 && parasiteRows[2].cull==YR_CULL_INFANTRY &&
        parasiteRows[2].system==YR_PARASITE_DEFAULT && parasiteRows[2].grapple==0,
        "numbered weapon and native fallback on invalid particle or target list");
    parasiteCount=0;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,27,"P08EXTRA");
    Verify(parasiteCount==3 && parasiteRows[0].warhead==0 && parasiteRows[1].warhead==3 &&
        parasiteRows[2].warhead==2 && parasiteRows[2].cull==0,
        "active numbered third and fourth slots use their own rules, duplicate elite binds once");
}
