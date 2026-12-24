// SPDX-License-Identifier: GPL-3.0-or-later
// The host binds a rule to (attacker type, warhead), then verifies visual
// names on each use. No object pointer or scenario state crosses this API.
bool HasParasite(const YR_ActionsV1& a) {
    return a.struct_size>=offsetof(YR_ActionsV1,parasite)+sizeof(a.parasite) && a.parasite;
}
void ReadParasite(State& s,const Rules& wh,const Rules& damage,int index) {
    if (!HasParasite(*s.api) || !wh.flag("Parasite",0)) return;
    YR_ParasiteV1 row{sizeof(row),0,index,YR_PARASITE_DEFAULT,YR_PARASITE_DEFAULT};
    auto mask=ImpactOverride(wh,"Parasite.CullingTarget",row.cull,[](auto& bits,std::string_view v,unsigned) {
        const auto name=Fold(v);
        if (name=="ALL") bits=YR_CULL_INFANTRY|YR_CULL_UNIT|YR_CULL_AIRCRAFT;
        else if (name=="INFANTRY") bits|=YR_CULL_INFANTRY;
        else if (name=="UNITS") bits|=YR_CULL_UNIT;
        else if (name=="AIRCRAFT") bits|=YR_CULL_AIRCRAFT;
        else if (name!="NONE") return false;
        return true;
    });
    if (mask!=Result::Applied) row.cull=YR_CULL_INFANTRY;
    const auto off=[](const char* name){return !_stricmp(name,"none") || !_stricmp(name,"<none>");};
    char name[128]{};
    if (wh.flag("Parasite.DisableParticleSystem",damage.flag("Parasite.DisableParticleSystem",0)))
        row.system=YR_PARASITE_OFF;
    else if (wh.text("Parasite.ParticleSystem",name)==Result::Applied) {
        if (off(name)) row.system=YR_PARASITE_OFF;
        else {
            const auto it=s.effects.systemIds.find(name);
            if (it!=s.effects.systemIds.end() && it->second>=0) row.system=it->second;
        }
    }
    auto grapple=wh.text("Parasite.GrappleAnim",name);
    if (grapple==Result::Missing)
        grapple=Rules{wh.ini,"AudioVisual"}.text("Parasite.GrappleAnim",name);
    if (grapple==Result::Applied) {
        if (off(name)) row.grapple=YR_PARASITE_OFF;
        else if (IndexAnims(s,wh.ini)) {
            const auto it=s.animNames.find(Fold(name));
            if (it!=s.animNames.end() && it->second>=0) row.grapple=it->second;
        }
    }
    if (row.cull!=YR_CULL_INFANTRY || row.grapple!=YR_PARASITE_DEFAULT || row.system!=YR_PARASITE_DEFAULT)
        s.parasites.emplace(index,row);
}
void BindParasite(State& s,const Rules& c,int kind) {
    if (kind==YR_TECHNO_BUILDING || !s.strikeReady || s.parasites.empty() || !HasParasite(*s.api)) return;
    // Creation uses the first two slots, but firing updates WeaponSlot to the
    // actual numbered weapon. Resolve named slots only during type binding.
    int seen[4]{};
    int seenCount=0;
    const auto slot=[&](const char* key,std::unordered_set<int>* overflow=nullptr) {
        char weapon[128]{},head[128]{};
        if (c.text(key,weapon)!=Result::Applied ||
            Rules{c.ini,weapon}.text("Warhead",head)!=Result::Applied) return;
        const auto pos=s.warheadIndex.find(head);
        if (pos==s.warheadIndex.end() || pos->second<0) return;
        const auto rule=s.parasites.find(pos->second);
        if (rule==s.parasites.end()) return;
        for (int n=0;n<seenCount;++n) if (seen[n]==pos->second) return;
        if (seenCount<4) seen[seenCount++]=pos->second;
        else if (!overflow || !overflow->insert(pos->second).second) return;
        s.api->parasite(&rule->second);
    };
    const bool numbered=c.flag("MultiWeapon",0) || c.number("TurretCount",0,0,INT_MAX)>0;
    const int count=numbered ? c.number("WeaponCount",0,0,INT_MAX):2;
    if (!count) return;
    slot(numbered ? "Weapon1":"Primary");
    if (count>=2) slot(numbered ? "Weapon2":"Secondary");
    slot(numbered ? "EliteWeapon1":"ElitePrimary");
    if (count>=2) slot(numbered ? "EliteWeapon2":"EliteSecondary");
    if (count<=2 || size_t(seenCount)==s.parasites.size()) return;
    // Dynamic INI keys have no reverse lookup. One bounded pass at bind time,
    // no per-shot scan. Duplicate heads retain first-slot registration order.
    std::unordered_set<int> overflow;
    const int last=(std::min)(count,127);
    for (int i=3;i<=last;++i) {
        char key[20];
        sprintf_s(key,"Weapon%d",i);
        slot(key,&overflow);
        sprintf_s(key,"EliteWeapon%d",i);
        slot(key,&overflow);
        if (size_t(seenCount)+overflow.size()==s.parasites.size()) break;
    }
}
