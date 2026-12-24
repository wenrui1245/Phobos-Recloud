// SPDX-License-Identifier: GPL-3.0-or-later
// Included in PhobosSimulation. Local presentation, excluded from all
// simulation digests and persistence. A cue is owned by the host provider.
struct BattleCues {
    struct Factors {
        float veteran=1,elite=1,controlled=1;
        bool operator==(const Factors&) const =default;
    };
    struct Values {
        Factors win,loss;
        float gain=-1,cost=-1,triumph{};
        bool operator==(const Values&) const =default;
    } base;
    struct Settings {
        float maxWin=1000,maxLoss=1000,maxTriumph=1000,winDecay=.01f,lossDecay=.01f,triumphDecay=.01f;
        float high=3000,low=100,good=2,bad=1.3f,enter=100,leave=.01f;
    } rules;
    struct Music {char combat[32]{},losing[32]{},trumpet[32]{};};
    enum Phase {Normal,Combat,Losing,Triumphal};
    struct Session {
        YR_BHouseV1 viewer{};
        int last=-1,reported=-1;
        float win{},loss{},triumph{};
        Phase phase=Normal;
        bool playing{};
    } local;
    YR_BNoticeV1 notice{};
    uint64_t casualty{},cue{};
    bool bound{},enabled{};
    std::map<std::string,Music,CaseLess> countries;
    std::map<std::string,Values,CaseLess> overrides;
    void reset() {
        local={};base={};rules={};bound=enabled=false;
        countries.clear();overrides.clear();
    }
};
