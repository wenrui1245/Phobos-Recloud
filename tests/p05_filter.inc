// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedInfo=reader.read_owner;
    const auto savedRel=reader.read_relation;
    const auto savedUnit=ops.actor;
    static unsigned control=0,flags=YR_HOUSE_KNOWN;
    static int life=75,promotion=1,driver=0,protection=1;
    static bool truncated=false;
    reader.read_owner=[](const YR_TechnoRefV1*,YR_OwnerInfoV1* v)->int32_t {
        *v={41,2,0,0,0,control};return YR_TECHNO_OK;
    };
    reader.read_relation=[](const YR_TechnoRefV1*,const YR_TechnoRefV1*,YR_HouseRelationV1* v)->int32_t {
        *v={41,42,3,flags};return YR_TECHNO_OK;
    };
    ops.actor=[](const YR_TechnoRefV1* ref,int slot,YR_BActorV1* v)->int32_t {
        if(slot!=-1 || ref->id!=75 || v->struct_size<sizeof(YR_BActorStateV1)) return 0;
        YR_BActorStateV1 t{};
        t.launcher.base.struct_size=truncated ? sizeof(YR_BActorV1) : sizeof(t);
        t.launcher.base.strength=life;t.launcher.base.driver_killed=driver;
        t.active=1;t.maximum=100;t.rank=promotion;t.curtain=protection;
        std::memcpy(v,&t,sizeof(t));return 1;
    };
    YR_BEventV1 f{sizeof(f),YR_B_SPECIAL_RULE};
    f.actor={19,100,74,YR_TECHNO_UNIT};f.owner={2,41,19};f.target={19,101,75,YR_TECHNO_UNIT};
    f.instance=74;f.type_index=2;f.data.scene.frame=1;
    auto verdict=[&](int code,int id,int original=1) {
        f.stage=YR_B_SPECIAL_RULE;f.kind=code;f.data.scene.resource=id;
        f.current=f.original=original;
        YR_BReplyV1 result{sizeof(result),-7};
        int rc=air[11](module.user,&f,&result);
        return rc==YR_B_SET ? result.value : rc==YR_B_PASS && result.value==-7 ? -1 : -2;
    };
    Verify(verdict(4,80,0)==-1 && verdict(4,81,0)==1,"N173 AI default and weapon allowance");
    Verify(verdict(4,80)==0 && verdict(4,0,0)==-1,"N173 final fire and ordinal rejection");
    control=YR_OWNER_HUMAN_CONTROL;
    Verify(verdict(4,80,0)==1 && verdict(4,80)==-1,"N173 campaign owner");
    Verify(verdict(7,80)==-1,"N184 inclusive maximum and valid rules below invalid map");
    life=76;Verify(verdict(7,80)==0,"N184 over maximum");
    life=25;Verify(verdict(7,80)==0,"N184 strict minimum");
    life=26;Verify(verdict(7,80)==-1,"N184 above minimum");
    promotion=0;Verify(verdict(7,80)==0 && verdict(7,81)==-1,"N184 promotion per weapon");
    promotion=2;driver=1;Verify(verdict(7,80)==0,"N184 empty driver seat");
    driver=0;f.target.kind=YR_TECHNO_AIRCRAFT;
    Verify(verdict(7,80)==-1,"N184 aircraft counts as unit");
    f.target.kind=YR_TECHNO_INFANTRY;Verify(verdict(7,80)==0,"N184 exclude infantry");
    f.target.kind=YR_TECHNO_UNIT;
    flags|=YR_HOUSE_ALLY;Verify(verdict(7,80)==0,"N184 capture");
    flags|=YR_HOUSE_PASSIVE;Verify(verdict(7,80)==-1,"N184 explicit neutral");
    flags|=YR_HOUSE_SELF;Verify(verdict(7,80)==0,"N184 self before neutral");
    flags=YR_HOUSE_KNOWN;
    life=99;truncated=true;Verify(verdict(7,80)==-1,"N184 truncated actor");
    life=75;truncated=false;
    --f.struct_size;Verify(verdict(7,80)==-1,"N184 short event");++f.struct_size;
    {
        auto candidate=f;
        candidate.stage=YR_B_FALLBACK;candidate.type_index=78;
        candidate.data.fallback={81,80,70,1,0,1,10,1,1};
        auto pick=[&] {
            YR_BReplyV1 result{sizeof(result),-7};
            const int rc=p05Fallback ? p05Fallback(module.user,&candidate,&result) : -1;
            return rc==YR_B_SET ? result.value : rc==YR_B_PASS && result.value==-7 ? -1 : -2;
        };
        Verify(pick()==-1,"N184 valid secondary preserves ordinary choice");
        life=76;Verify(pick()==0,"N184 secondary over maximum goes to primary");
        life=75;candidate.target.kind=YR_TECHNO_INFANTRY;
        Verify(pick()==0,"N184 excluded class prevents secondary");
        candidate.owner.id=43;Verify(pick()==-1,"N184 stale owner does not veto");
        candidate.owner=f.owner;candidate.data.fallback.secondary=0;
        Verify(pick()==-1,"N184 secondary Fetch_ID is not an ordinal");
        candidate.data.fallback.secondary=81;candidate.data.fallback.primary=80;
        Verify(pick()==-1,"N184 primary denial cannot force secondary at FALLBACK");
    }
    f.stage=YR_B_ELIGIBLE;f.data.combat={};
    auto automatic=[&](int weapon) {
        YR_BReplyV1 result{sizeof(result),1};
        f.data.combat.weapon=weapon;
        return p05Eligible && p05Eligible(module.user,&f,&result)==YR_B_SET && result.value==0;
    };
    Verify(automatic(80) && automatic(-1) && !automatic(81),"N173 auto per weapon");
    protection=0;Verify(!automatic(80),"N173 protection expired");
    protection=1;control=0;Verify(!automatic(80),"N173 AI ignores human auto");
    control=YR_OWNER_HUMAN_CONTROL;f.target.generation=20;
    Verify(!automatic(80),"N173 generation mismatch");f.target.generation=19;
    reader.read_owner=nullptr;Verify(!automatic(80),"N173 missing control");
    reader.read_owner=savedInfo;reader.read_relation=savedRel;ops.actor=savedUnit;
}
