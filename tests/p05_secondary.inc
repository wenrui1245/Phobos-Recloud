// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 f{sizeof(f),YR_B_FALLBACK};
    f.actor={19,100,74,YR_TECHNO_UNIT};f.target={19,101,75,YR_TECHNO_UNIT};
    f.owner={2,41,19};f.type_index=78;f.original=f.current=1;
    auto& v=f.data.fallback;
    v={81,80,70,1,0,1,10,1,1};
    const auto locked=[&] {
        YR_BReplyV1 result{sizeof(result),1};
        const int rc=p05Fallback ? p05Fallback(module.user,&f,&result) : -1;
        Verify((rc==YR_B_SET && result.value==0) || (rc==YR_B_PASS && result.value==1),
            "N086 preserve fallback default");
        return rc==YR_B_SET;
    };
    Verify(!locked(),"N086 type absent");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,78,"P05Default");
    Verify(locked(),"N086 ordinary fallback");
    const auto bindLow=[&](const char* id){module.configure(module.user,&cfg,YR_TECHNO_UNIT,78,id);};
    bindLow("P05Low");v.rounds=2;
    Verify(locked(),"N086 above low threshold");
    v.rounds=1;Verify(!locked(),"N086 wildcard at threshold preserves native choice");
    v.rounds=0;v.available=0;
    Verify(!locked(),"N086 wildcard below cost");
    bindLow("P05LowDefault");Verify(!locked(),"N086 zero default threshold");
    v.rounds=1;v.available=1;Verify(locked(),"N086 default above zero");
    bindLow("P05LowPrimary");Verify(locked(),"N086 primary only");
    bindLow("P05LowInfinite");Verify(locked(),"N086 unlimited magazine");
    bindLow("P05Low");v.rounds=-1;Verify(locked(),"N086 unknown rounds");
    bindLow("P05Default");v.rounds=0;Verify(locked(),"N086 threshold cleared on rebind");
    v.rounds=10;
    v.airborne=1;
    Verify(locked(),"N086 AA default locked");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,78,"P05AntiAir");
    Verify(!locked(),"N086 opted-in AA");
    v.aa=0;Verify(locked(),"N086 non-AA projectile");
    v.aa=1;v.airborne=0;Verify(locked(),"N086 landed aircraft");
    const auto actor=ops.actor;
    static int below=1;
    ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* a)->int32_t {
        if(slot!=-1 || a->struct_size<sizeof(YR_BActorStateV1)) return 0;
        YR_BActorStateV1 t{};
        t.launcher.base.struct_size=sizeof(t);t.launcher.base.strength=10;
        t.active=1;t.underground=below;
        std::memcpy(a,&t,sizeof(t));return 1;
    };
    v.primary=80;v.secondary=81;
    Verify(!locked(),"N086 underground AU exception");
    below=0;Verify(locked(),"N086 resurfaced");
    ops.actor=nullptr;Verify(!locked(),"N086 missing layer");
    ops.actor=actor;
    f.target.generation=20;Verify(!locked(),"N086 stale target");
    f.target={};v.layer=-1;Verify(locked(),"N086 cell");
    f.current=0;Verify(!locked(),"N086 existing veto");f.current=1;
    --f.struct_size;Verify(!locked(),"N086 truncated");++f.struct_size;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,78,"P05Gunner");
    Verify(!locked(),"N086 gunner rebind");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,78,"P05Default");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,78,"T");
    Verify(!locked(),"N086 no obsolete restrictions");
}
