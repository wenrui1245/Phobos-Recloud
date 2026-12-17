// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "adjacency_api.h"
#include <cstring>
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>
#include <unordered_map>
#include <utility>
namespace PhobosPlacement {
class ProviderRules {
public:
    void clear() noexcept {
        rules_.clear();
        noAreaDuringBuildupCount_ = 0;
    }
    void add(int index, bool noAreaDuringBuildup, const char* allowedIDs, const char* disallowedIDs,
             bool prohibit, int (__cdecl *find)(const char*)) {
        if (index < 0) return;
        const auto i = static_cast<std::size_t>(index);
        if (i >= rules_.size()) {
            if (!noAreaDuringBuildup && (!allowedIDs || !*allowedIDs) && (!disallowedIDs || !*disallowedIDs)) return;
            rules_.resize(i+1);
        }
        Rule& r = rules_[i];
        if (r.noAreaDuringBuildup != noAreaDuringBuildup) {
            if (noAreaDuringBuildup) ++noAreaDuringBuildupCount_;
            else --noAreaDuringBuildupCount_;
        }
        r.noAreaDuringBuildup = noAreaDuringBuildup;
        r.prohibit = prohibit;
        r.allow = parse(allowedIDs, find);
        r.disallow = parse(disallowedIDs, find);
    }
    uint32_t flags(int target) const noexcept {
        const Rule* t = rule(target);
        uint32_t result = 0;
        if (noAreaDuringBuildupCount_ != 0 ||
            (t && (!t->allow.empty() || !t->disallow.empty()))) {
            result |= PH_ADJ_FILTER;
        }
        if (t && t->prohibit && !t->disallow.empty()) result |= PH_ADJ_VETO;
        if (t && t->noAreaDuringBuildup) result |= PH_ADJ_NO_BUILDUP;
        return result;
    }
    int test(int target, int provider, bool sameOwner, bool underConstruction) const noexcept {
        const Rule* p = rule(provider);
        if (underConstruction && p && p->noAreaDuringBuildup) return 0;
        const Rule* t = rule(target);
        if (!t) return 1;
        if (!t->allow.empty() && !contains(t->allow, provider)) return 0;
        if (sameOwner && contains(t->disallow, provider)) return t->prohibit ? -1 : 0;
        return 1;
    }
private:
    struct Rule {
        std::vector<int> allow, disallow;
        bool noAreaDuringBuildup = false, prohibit = false;
    };
    static bool delimiter(char c) noexcept {
        return c == ',' || c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
    }
    static bool contains(const std::vector<int>& ids, int id) noexcept {
        return std::binary_search(ids.begin(), ids.end(), id);
    }
    const Rule* rule(int index) const noexcept {
        return index >= 0 && static_cast<std::size_t>(index) < rules_.size()
            ? &rules_[static_cast<std::size_t>(index)] : nullptr;
    }
public:
    static std::vector<int> parse(const char* text, int (__cdecl *find)(const char*)) {
        std::vector<int> out;
        if (!text || !*text) return out;
        std::string token;
        for (const char* p = text; ; ++p) {
            if (*p && !delimiter(*p)) { token.push_back(*p); continue; }
            if (!token.empty()) {
                if (find && _stricmp(token.c_str(),"none") && _stricmp(token.c_str(),"<none>")) {
                    const int id = find(token.c_str());
                    if (id >= 0) out.push_back(id);
                }
                token.clear();
            }
            if (!*p) break;
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }
private:
    std::vector<Rule> rules_;
    std::size_t noAreaDuringBuildupCount_ = 0;
};

class ExtraRules {
    struct Target {
        std::vector<int> allow, disallow;
        int prohibitDistance;
    };
    std::unordered_map<int,bool> units;
    std::unordered_map<int,Target> targets;
public:
    void clear() noexcept { units.clear(); targets.clear(); }
    void addUnit(int key,bool ally) { units.insert_or_assign(key,ally); }
    void addTarget(int id,std::vector<int> allowed,std::vector<int> denied,int radius) {
        // Both lists have already been sorted and deduplicated by parse().
        if (allowed.empty() && denied.empty() && !radius) targets.erase(id);
        else targets.insert_or_assign(id,Target{std::move(allowed),std::move(denied),radius});
    }
    bool accepts(int target,int key,bool own) const noexcept {
        const auto unit=units.find(key);
        if (unit==units.end() || (!own && !unit->second)) return false;
        const auto it=targets.find(target);
        if (it==targets.end()) return true;
        const auto& r=it->second;
        if (!r.allow.empty() && !std::binary_search(r.allow.begin(),r.allow.end(),key)) return false;
        return !std::binary_search(r.disallow.begin(),r.disallow.end(),key);
    }
    int distance(int target) const noexcept {
        const auto it=targets.find(target);
        return it==targets.end()?0:it->second.prohibitDistance;
    }
};
} // namespace PhobosPlacement
