// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "yrpp_b_api.h"
#include "techno_ref_api.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <string>
#include <unordered_set>
#include <vector>
#include <unordered_map>

namespace PhobosDisplay {
inline bool equal(std::string_view v,const char* token) noexcept {
    return v.size()==std::strlen(token) && !_strnicmp(v.data(),token,v.size());
}
inline bool clear(std::string_view v) noexcept {
    return equal(v,"none") || equal(v,"<none>");
}

// The host supplies the state of this one cameo. Never infer ownership,
// prerequisite eligibility or buildability from grey art.
using BuildingLayer = bool (*)(int,int) noexcept;
bool AllowBuildingLayer(int layer,int id) noexcept;
using CountReader = decltype(YR_BOperationsV1::prerequisite);
inline CountReader CountCallback(const YR_BOperationsV1* ops) noexcept {
    constexpr auto bytes=offsetof(YR_BOperationsV1,prerequisite)+sizeof(CountReader);
    return ops && ops->struct_size>=bytes ? ops->prerequisite : nullptr;
}
struct Art {
    char selected[4][64]{};
    char missing[64]{},overlay[64]{"pips.shp"},overlayPalette[64]{};
    std::array<int32_t,4> frames{-1,-1,-1,-1};
    bool customPalette{},fourFrames{};
    std::unordered_map<uint64_t,std::array<char,64>> grey;
    void bindGrey(const PhobosRules::Rules& art,uint64_t key) noexcept {
        if (!grey.empty()) grey.erase(key);
        if (!fourFrames) return;
        std::array<char,64> pcx{};
        const auto result=YRpp::Ini::Read<66>(art.ini,art.section,"GreyCameoPCX",YR_INI_ART,YR_INI_ART,
            [&](std::string_view v){
                if (v.size()<5 || v.size()>=pcx.size() || v.find('.')!=v.size()-4 ||
                    v.find_first_of("/\\:*?\"<>|\r\n\t")!=v.npos || !equal(v.substr(v.size()-4),".pcx"))
                    return false;
                std::memcpy(pcx.data(),v.data(),v.size());
                return true;
            });
        if (result==YRpp::Ini::Result::Applied) try {grey.emplace(key,pcx);} catch (...) {}
    }
    void bind(const YR_SidebarConfigV2& c) noexcept {
        *this={};
        const auto asset=[&](const char* key,char (&out)[64],bool pcx) {
            YRpp::Ini::Read<66>(c,"AudioVisual",key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v){
                if (clear(v) || (pcx && equal(v,"xxicon.shp"))) {out[0]=0;return true;}
                if (v.size()<5 || v.size()>=sizeof(out) || v.find('.')!=v.size()-4 ||
                    v.find_first_of("/\\:*?\"<>|\r\n\t")!=v.npos) return false;
                const auto ext=v.substr(v.size()-4);
                if (!equal(ext,".shp") && !(pcx && equal(ext,".pcx"))) return false;
                return PhobosRules::Text::ParseName(v,out);
            });
        };
        asset("MissingCameo",missing,true);
        asset("SelectedVehicleMissingPCX",selected[YR_TECHNO_UNIT],true);
        asset("SelectedInfantryMissingPCX",selected[YR_TECHNO_INFANTRY],true);
        asset("SelectedAircraftMissingPCX",selected[YR_TECHNO_AIRCRAFT],true);
        asset("SelectedBuildingMissingPCX",selected[YR_TECHNO_BUILDING],true);
        asset("Cameo.OverlayShapes",overlay,false);
        YRpp::Ini::Read<128>(c,"AudioVisual","Cameo.OverlayPalette",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v){
                if (clear(v) || equal(v,"palette.pal")) {customPalette=false;overlayPalette[0]=0;return true;}
                if (v.size()<5 || v.size()>=sizeof(overlayPalette) || v.find_first_of("/\\:*?\"<>|\r\n\t")!=v.npos ||
                    !equal(v.substr(v.size()-4),".pal")) return false;
                if (!PhobosRules::Text::ParseName(v,overlayPalette)) return false;
                customPalette=true;return true;
            });
        YRpp::Ini::Read<128>(c,"AudioVisual","Cameo.OverlayFrames",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v){
                std::array<int32_t,4> pending{-1,-1,-1,-1};
                if (!clear(v)) {
                    // Up to four frame numbers, parsed once at scenario bind.
                    for (size_t i=0;i<pending.size();++i) {
                        const auto pos=v.find(',');
                        if (!YRpp::Ini::Integer(v.substr(0,pos),pending[i])) return false;
                        if (pos==v.npos) {
                            fourFrames=i==3;
                            frames=pending;
                            return true;
                        }
                        v.remove_prefix(pos+1);
                    }
                    return false;
                }
                frames=pending;
                fourFrames=false;
                return true;
            });
    }
    int32_t answer(const YR_BEventV1* e,YR_BReplyV1* r,
                   BuildingLayer allow=nullptr,CountReader read=nullptr) const noexcept {
        if (!e || e->struct_size<sizeof(*e) || e->stage!=YR_B_CAMEO ||
            !r || r->struct_size<sizeof(*r) || e->original || e->current || e->type_index<0)
            return YR_B_PASS;
        // The two file pointers are aliases in YR_BReplyV1. The host copies
        // the SHP before requesting its palette. Older hosts skip custom PALs.
        if (e->kind==6) {
            if (e->position.z<2 || e->position.z>4 || !customPalette || !*overlayPalette || !*overlay) return YR_B_PASS;
            r->value=1;r->palette_file=overlayPalette;r->count=0;
            return YR_B_SET;
        }
        // Optional selected-panel PCX. The host still tries the global
        // fallback if the requested surface cannot actually be loaded.
        if (e->kind==5) {
            if (!e->instance && *missing) {
                r->value=1;r->shape_file=missing;r->count=0;
                return YR_B_SET;
            }
            const int family=e->instance==40 ? YR_TECHNO_UNIT : e->instance==16 ? YR_TECHNO_INFANTRY :
                e->instance==3 ? YR_TECHNO_AIRCRAFT : e->instance==7 ? YR_TECHNO_BUILDING : -1;
            if (family<0) return YR_B_PASS;
            const std::string_view name=selected[family];
            if (name.size()<5 || !equal(name.substr(name.size()-4),".pcx")) return YR_B_PASS;
            r->value=1;r->shape_file=selected[family];r->count=0;
            return YR_B_SET;
        }
        const char* file=missing;
        int frame=0;
        if (e->kind) {
            // Override an already visible locked card only. Never grant a
            // preview or reinterpret restricted as missing prerequisites.
            if (e->kind==1) {
                if (!fourFrames || e->position.x!=1 || e->position.y!=1 || grey.empty()) return YR_B_PASS;
                const int family=e->instance==40 ? YR_TECHNO_UNIT : e->instance==16 ? YR_TECHNO_INFANTRY :
                    e->instance==3 ? YR_TECHNO_AIRCRAFT : e->instance==7 ? YR_TECHNO_BUILDING : -1;
                if (family<0) return YR_B_PASS;
                const auto it=grey.find(uint64_t(e->type_index)*4+family);
                if (it==grey.end()) return YR_B_PASS;
                r->value=1;r->shape_file=it->second.data();r->count=0;
                return YR_B_SET;
            }
            // Only building cards receive 3/4. Their type RTTI (7) and
            // per-family index are distinct, as in radar_rules.inc.
            if (unsigned(e->position.x)>1 || unsigned(e->position.y)>1 ||
                !*overlay) return YR_B_PASS;
            file=overlay;
            if (e->kind==2 && e->position.x) {
                // The fourth entry overrides the third even when negative.
                frame=frames[2+int(fourFrames && e->position.y)];
            } else if ((e->kind==3 || e->kind==4) && e->instance==7 && allow &&
                e->owner.id>=0 && e->owner.slot>=0 && e->owner.generation) {
                const bool automatic=e->kind==3;
                frame=frames[automatic ? 1 : 0];
                if (frame<0 || (automatic && (e->position.x || e->position.y)) ||
                    !allow(e->kind,e->type_index)) return YR_B_PASS;
                if (!automatic) {
                    YR_BPrerequisiteV1 facts{sizeof(facts)};
                    if (!read || read(e->owner,YR_TECHNO_BUILDING,e->type_index,&facts)!=1 ||
                        facts.struct_size<sizeof(facts) || facts.active<0 || facts.virtual_count<0 ||
                        unsigned(facts.building_requirement)>1) return YR_B_PASS;
                    // Owned includes limbo. A positive native requirement may
                    // represent a live upgrade or main form, or a virtual grant.
                    if (!facts.active && (!facts.building_requirement || facts.virtual_count))
                        return YR_B_PASS;
                }
            } else return YR_B_PASS;
        }
        if (!*file || frame<0) return YR_B_PASS;
        const bool palette=e->kind>=2 && customPalette && *overlayPalette;
        if (palette && e->position.z!=1) return YR_B_PASS;
        r->value=1;r->shape_file=file;r->count=uint32_t(frame);r->dx=palette;
        return YR_B_SET;
    }
};

// The page exists only during the host call. Do not touch the simulation
// generator or seed the CRT. Keep the same reservoir choice for legacy hosts.
inline void LoadingNote(const YR_BEventV1& e,uint64_t seed) noexcept try {
    if (e.struct_size<sizeof(e) || e.stage!=YR_B_UI_OPTION || e.kind!=YR_B_UI_LOADING_NOTE ||
        e.position.x<32 || e.position.y<36) return;
    const auto& p=e.data.page;
    if (!p.config || !p.config->read || !p.stage) return;
    const auto& c=*p.config;
    uint32_t only{},two{};
    int width=700;
    YRpp::Ini::Read<32>(c,"Basic","UseMapTipsOnly",YR_INI_MAP,YR_INI_MAP,
        [&](auto v){return YRpp::Ini::Boolean(v,only);});
    char selected[32]{};
    std::vector<std::string> sequence;
    size_t first=0;
    std::unordered_set<std::string> known;
    auto gather=[&](uint32_t layer,const char* section) {
        // Contiguous Tip0..Tip1023. Stop at the first absent/invalid label.
        for (int i=0;i<1024;++i) {
            char name[16]{};
            std::snprintf(name,sizeof(name),"Tip%d",i);
            const auto status=YRpp::Ini::Read<34>(c,section,name,layer,layer,[&](std::string_view v) {
                if (v.empty() || v.size()>31 || clear(v) || (v.size()>=6 && !_strnicmp(v.data(),"NOSTR:",6)) ||
                    v.find_first_of("\r\n\t")!=v.npos) return false;
                std::string folded(v);
                for (char& ch:folded) if (ch>='a' && ch<='z') ch-=32;
                if (!known.emplace(std::move(folded)).second) return true;
                if (e.position.z==1) sequence.emplace_back(v);
                seed+=0x9e3779b97f4a7c15ULL;
                auto n=seed;
                n=(n^(n>>30))*0xbf58476d1ce4e5b9ULL;
                n=(n^(n>>27))*0x94d049bb133111ebULL;
                if ((n^(n>>31))%known.size()==0) {
                    first=known.size()-1;
                    std::memcpy(selected,v.data(),v.size());
                    selected[v.size()]=0;
                }
                return true;
            });
            if (status!=YRpp::Ini::Result::Applied) break;
        }
    };
    gather(YR_INI_MAP,"Basic");
    if (!only) {
        gather(YR_INI_RULES,"General");
        if (!p.observer && !p.campaign && p.country && *p.country) gather(YR_INI_RULES,p.country);
    }
    if (!selected[0]) return;
    YRpp::Ini::Read<32>(c,"General","TipBarWidth",YR_INI_RULES,YR_INI_RULES,[&](auto text) {
        int value{};
        if (!YRpp::Ini::Integer(text,value) || value<32 || value>8192) return false;
        width=value;return true;
    });
    YRpp::Ini::Read<32>(c,"General","TipBarTwoLines",YR_INI_RULES,YR_INI_RULES,
        [&](auto v){return YRpp::Ini::Boolean(v,two);});
    width=(std::min)(width,e.position.x);
    const int lines=two && e.position.y>=56 ? 2 : 1;
    if (!p.stage(selected,width,lines)) return;
    // z=1 advertises a playlist. Copy each unique key once during page setup.
    for (size_t i=1;i<sequence.size();++i)
        if (!p.stage(sequence[(first+i)%sequence.size()].c_str(),width,lines)) break;
} catch (...) {} // a missing hint must never prevent loading
}
