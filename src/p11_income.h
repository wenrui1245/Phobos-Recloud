// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "income_notice.inc"
#include "techno_ref_api.h"
#include <cstddef>
#include <unordered_map>

namespace PhobosIncome {
// Only enabled building types have entries. No live actor, amount, timer or
// borrowed callback is kept by this policy. Local labels own only copied data.
struct Sites {
    Style defaults{};
    bool bound{};
    std::unordered_map<int,Style> enabled;

    template<class Parser>
    void bind(const PhobosRules::Rules& type,int index,Parser parse) noexcept {
        if (index<0) return;
        enabled.erase(index);
        if (!type.ini.read || !type.section || !*type.section) return;
        try {
            if (!bound) {
                Style base;
                base.bind({type.ini,"AudioVisual"},true,parse);
                defaults=base;
                bound=true;
            }
            auto entry=defaults;
            entry.bind(type,false,parse);
            if (entry.enabled && entry.audience) enabled.emplace(index,entry);
        } catch (...) {} // leave this type disabled on configuration failure
    }
    // SETTLED.type_index is the ore slot or -1. Read the current building.
    const Style* resolve(const YR_BEventV1& e,const YR_TechnoReaderV1* reader,int* type=nullptr) const noexcept {
        if (enabled.empty() || e.struct_size<sizeof(e) || e.stage!=YR_B_SETTLED ||
            (e.kind!=YR_B_SETTLED_ORE && e.kind!=YR_B_SETTLED_GRIND && e.kind!=YR_B_SETTLED_REPAIR) ||
            !e.original || !e.actor.generation || !e.actor.registration ||
            e.actor.kind!=YR_TECHNO_BUILDING || e.owner.id<0 || !e.owner.generation ||
            !reader || reader->struct_size<offsetof(YR_TechnoReaderV1,read_effect_summary) ||
            !reader->read) return nullptr;
        YR_TechnoSnapshotV1 site{};
        if (reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&site)!=YR_TECHNO_OK ||
            site.type_index<0 || site.owner_id!=e.owner.id || site.strength<=0 ||
            (site.flags&YR_TECHNO_IN_LIMBO)) return nullptr;
        const auto it=enabled.find(site.type_index);
        if (it==enabled.end() || !it->second.accepts(e)) return nullptr;
        if (type) *type=site.type_index;
        return &it->second;
    }
};
}
