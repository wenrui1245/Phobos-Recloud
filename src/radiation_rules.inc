// SPDX-License-Identifier: GPL-3.0-or-later
void BindRadiation(State& s,const Rules& g) {
    auto& a=s.radiation;
    const int bullet=s.chutesReady ? a.defaultBullet : -1;
    // A type rebind can follow Restore. The old profiles must survive
    // until every live site's stable ordinal has been checked against
    // the rebuilt catalogue, including on early returns.
    struct Check {
        Radiation& dst;
        std::vector<Radiation::Profile> old;
        ~Check() {
            for (const auto& [id,site]:dst.book.live) {
                const auto& r=site.row;
                if (unsigned(r.type)>=old.size() || !dst.validRow(r) || old[r.type]!=dst.types[r.type]) {
                    dst.clear();
                    return;
                }
            }
        }
    } check{a,{}};
    if (!a.book.live.empty()) check.old.swap(a.types);
    a.beginRules();
    a.defaultBullet=bullet;
    if (!a.emit) return;
    const Rules base{g.ini,"Radiation"};
    const bool global=base.flag("UseGlobalRadApplicationDelay",1)!=0;
    auto bind=[&](const Rules& c) {
        const auto before=a.types.size();
        FieldRules::bindType(a,c,global);
        if (before==a.types.size()) return;
        auto& profile=a.types.back();
        const auto index=s.warheadIndex.find(profile.warhead);
        profile.ordinal=index==s.warheadIndex.end() ? -1 : index->second;
    };
    bind(base);
    if (!s.entries || !s.entries->keys) return;
    ClientKeys list;
    list.read(*s.entries,g.ini,"RadiationTypes");
    if (list.failed) return;
    for (const auto& k:list.names) {
        char name[128]{};
        if (Rules{g.ini,"RadiationTypes"}.text(k.c_str(),name)==Result::Applied)
            bind(Rules{g.ini,name});
    }
}
int32_t __cdecl FieldDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    return s.ops && s.runs.ready && s.radiation.emit ? FieldRules::answer(s.radiation,*s.ops,*e,*out) : YR_B_PASS;
} catch (...) {return YR_B_PASS;}
void TickFields(State& s,uint64_t token,int frame) noexcept try {
    auto& a=s.radiation;
    if (!a.emit || !s.ops || a.book.live.empty() || !s.runs.ready) return;
    uint64_t generation=a.book.generation;
    if (!generation) {
        YR_SessionInfoV1 session{};
        if (!s.reader || !s.reader->read_session || s.reader->read_session(&session)!=YR_TECHNO_OK) return;
        generation=session.generation;
    }
    a.tick(frame,*s.ops,token,generation);
} catch (...) {}
