// SPDX-License-Identifier: GPL-3.0-or-later
// Mix RadarJammerClass::Update. Compile both receiver sets at bind;
// the host indexes emitter/receiver positions and snapshots alliances.
bool JamList(State& s,const Rules& c,const char* field,std::unordered_set<int>& dst) {
    return YRpp::Ini::Read<4096>(c.ini,c.section,field,YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view text) {
            std::unordered_set<int> parsed;
            while (!text.empty()) {
                const auto end=text.find_first_of(", \t");
                const auto name=YRpp::Ini::Trim(text.substr(0,end));
                if (name.size()>=128) return false;
                if (!name.empty() && Fold(name)!="NONE" && Fold(name)!="<NONE>") {
                    const int type=BuildingTypeIndex(s,name,-1);
                    if (type<0) return false;
                    parsed.insert(type);
                }
                if (end==text.npos) break;
                text=YRpp::Ini::Trim(text.substr(end+1));
            }
            dst.swap(parsed);
            return true;
        })!=Result::Invalid;
}
void BindRadar(State& s,const Rules& c,uint64_t key) {
    auto& r=s.radar;
    r.stealth.erase(key);r.emitters.erase(key);
    unsigned mask=UINT_MAX;
    // The host fingerprints every shared read, including an absent key.
    // Only storing the display rule depends on the local subscription.
    if (PhobosCargo::Houses(c,"RadarInvisibleToHouse",mask) && s.ui && mask!=UINT_MAX)
        r.stealth.emplace(key,mask);
    if (!s.economy) return;
    const int delay=c.number("RadarJamDelay",r.delay,INT_MIN,INT_MAX);
    if (delay!=r.delay) r.delays.insert_or_assign(key,delay);
    else r.delays.erase(key);
    State::Jam p;
    if (r.normal!=UINT_MAX) p.mask=r.normal;
    if (!PhobosCargo::Houses(c,"RadarJamHouses",p.mask) ||
        !JamList(s,c,"RadarJamAffect",p.allow) || !JamList(s,c,"RadarJamIgnore",p.deny)) return;
    if (p.mask!=4 || !p.allow.empty() || !p.deny.empty()) r.emitters.emplace(key,std::move(p));
}
int32_t JamDecision(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    // ares_radar_jam.cpp sends type RTTI, not the object's RTTI.
    const int k=e.instance==40 ? YR_TECHNO_UNIT : e.instance==16 ? YR_TECHNO_INFANTRY :
        e.instance==3 ? YR_TECHNO_AIRCRAFT : e.instance==7 ? YR_TECHNO_BUILDING : -1;
    const auto [receiver,relation,neutral]=e.position;
    if (k<0 || receiver<0 || (relation!=1 && relation!=2 && relation!=4) ||
        unsigned(neutral)>1 || (relation==1 && neutral)) return YR_B_PASS;
    const auto it=s.radar.emitters.find(uint64_t(e.type_index)*4+k);
    if (it==s.radar.emitters.end()) return YR_B_PASS;
    const auto& p=it->second;
    out.value=(p.mask&(relation|(neutral ? 8:0))) && !p.deny.contains(receiver) &&
        (p.allow.empty() || p.allow.contains(receiver));
    return YR_B_SET;
}
// Mix Techno/Hooks.cpp:1601, EnumFunctions.cpp:5. A03 supplies
// owner -> viewer independently of the native reverse check.
int32_t RadarStealth(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    if (s.radar.stealth.empty() || !s.reader || !s.reader->read || !e.actor.registration ||
        !e.actor.generation || e.actor.id<=0 || e.owner.generation!=e.actor.generation || e.owner.id<=0 ||
        e.owner.slot<0 || e.instance<0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
        (e.type_index!=1 && e.type_index!=3)) return YR_B_PASS;
    const auto& a=e.data.audience;
    if (a.subject.slot!=e.owner.slot || a.subject.id!=e.owner.id ||
        a.subject.generation!=e.owner.generation || a.viewer.generation!=e.owner.generation ||
        a.viewer.slot!=e.instance || a.viewer.id<=0 || a.relation<1 || a.relation>3) return YR_B_PASS;
    const bool self=a.relation==1;
    if (self!=(e.instance==e.owner.slot) || self!=(a.viewer.id==e.owner.id)) return YR_B_PASS;
    // Capture preserves the object's registration. The audience is only
    // meaningful for the house that still owns it at the snapshot read.
    YR_TechnoSnapshotV1 obj{};
    if (s.reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&obj)!=YR_TECHNO_OK ||
        obj.owner_id!=e.owner.id || obj.type_index<0) return YR_B_PASS;
    const auto it=s.radar.stealth.find(uint64_t(obj.type_index)*4+e.actor.kind);
    if (it==s.radar.stealth.end()) return YR_B_PASS;
    const unsigned mask=it->second;
    const unsigned audience=self ? 1u : (a.relation==2 ? 2u : 4u) | (e.type_index==3 ? 8u : 0u);
    out.value=(mask&audience)!=0;
    return YR_B_SET;
}
