// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/provider_rules.h"

static void CheckProviderRules(void (*verify)(bool, const char*)) {
    using namespace PhobosPlacement;

    int (__cdecl *find)(const char*) = [](const char* name) -> int {
        if (std::strcmp(name, "A") == 0) return 10;
        if (std::strcmp(name, "B") == 0) return 20;
        if (std::strcmp(name, "C") == 0) return 30;
        return -1;
    };

    ProviderRules defaults;
    verify(defaults.flags(0) == 0, "default rules have no flags");
    verify(defaults.test(0, 10, true, false) == 1, "default test allows owned provider");
    verify(defaults.test(0, 20, false, true) == 1, "default test allows ally while building");

    const std::vector<int> parsed = ProviderRules::parse("B A B none <none> Missing", find);
    verify(parsed.size() == 2 && parsed[0] == 10 && parsed[1] == 20,
           "parse keeps sorted unique known ids");
    verify(ProviderRules::parse(nullptr, find).empty(), "parse treats null as empty");

    ProviderRules rules;
    rules.add(1, false, "A", nullptr, false, find);
    verify(rules.flags(1) == PH_ADJ_FILTER, "allow list requests filter");
    verify(rules.test(1, 10, false, false) == 1, "allow list permits listed ally");
    verify(rules.test(1, 20, true, false) == 0, "allow list rejects unlisted owner");
    verify(rules.flags(2) == 0, "unknown target has no flags");

    rules.add(2, false, nullptr, "B", false, find);
    verify(rules.flags(2) == PH_ADJ_FILTER, "disallow list requests filter");
    verify(rules.test(2, 20, true, false) == 0, "disallow list rejects owned provider");
    verify(rules.test(2, 20, false, false) == 1, "disallow list ignores allied provider");
    verify(rules.test(2, 10, true, false) == 1, "disallow list permits other provider");

    rules.add(3, false, nullptr, "B", true, find);
    verify(rules.flags(3) == (PH_ADJ_FILTER | PH_ADJ_VETO),
           "prohibit with disallow requests filter and veto");
    verify(rules.test(3, 20, true, false) == -1, "prohibit strictly vetoes owned provider");
    verify(rules.test(3, 20, false, false) == 1, "prohibit does not veto ally");
    verify(rules.test(3, 10, true, false) == 1, "prohibit does not veto unlisted provider");

    rules.add(4, false, "A", "A", true, find);
    verify(rules.flags(4) == (PH_ADJ_FILTER | PH_ADJ_VETO),
           "allow and disallow with prohibit requests both flags");
    verify(rules.test(4, 10, true, false) == -1, "allowed provider can still be vetoed");
    verify(rules.test(4, 20, true, false) == 0, "unlisted provider is filtered before veto");

    rules.add(5, false, "A", nullptr, true, find);
    verify(rules.flags(5) == PH_ADJ_FILTER, "prohibit without disallow does not request veto");
    rules.add(5, false, nullptr, nullptr, true, find);
    verify(rules.flags(5) == 0, "cleared lists do not request veto");
    verify(rules.test(5, 10, true, false) == 1, "prohibit with empty disallow allows owner");

    rules.add(6, false, "Missing", "Missing", true, find);
    verify(rules.flags(6) == 0, "unresolved lists do not request flags");
    verify(rules.test(6, 10, true, false) == 1, "unresolved lists do not affect test");

    rules.add(10, true, nullptr, nullptr, false, find);
    verify(rules.flags(0) == PH_ADJ_FILTER, "buildup provider requests filter for every target");
    verify(rules.flags(10) == (PH_ADJ_FILTER | PH_ADJ_NO_BUILDUP), "construction also suppresses extra range");
    verify(rules.flags(999) == PH_ADJ_FILTER, "buildup provider filters unknown target");
    verify(rules.flags(3) == (PH_ADJ_FILTER | PH_ADJ_VETO),
           "buildup filter combines with target veto");
    verify(rules.test(1, 10, true, true) == 0, "buildup provider is skipped under construction");
    verify(rules.test(1, 10, true, false) == 1, "buildup provider is allowed when complete");
    verify(rules.test(1, 20, false, true) == 0, "target allow list still filters while building");

    ProviderRules updates;
    updates.add(1, false, "A", nullptr, false, find);
    updates.add(1, false, "B", nullptr, false, find);
    verify(updates.flags(1) == PH_ADJ_FILTER, "overridden allow list keeps filter");
    verify(updates.test(1, 10, true, false) == 0, "override removes old allow entry");
    verify(updates.test(1, 20, true, false) == 1, "override replaces allow entry");
    updates.add(1, false, nullptr, "C", true, find);
    verify(updates.flags(1) == (PH_ADJ_FILTER | PH_ADJ_VETO),
           "override replaces lists and prohibit flag");
    verify(updates.test(1, 20, true, false) == 1, "override clears old allow list");
    verify(updates.test(1, 30, true, false) == -1, "override installs new veto");
    updates.add(1, false, nullptr, nullptr, false, find);
    verify(updates.flags(1) == 0, "updating same index to empty clears flags");
    verify(updates.test(1, 30, true, false) == 1, "updating same index to empty clears veto");

    ProviderRules repeated;
    repeated.add(2, true, nullptr, nullptr, false, find);
    repeated.add(2, true, nullptr, nullptr, false, find);
    verify(repeated.flags(0) == PH_ADJ_FILTER, "repeated buildup add keeps filter");
    repeated.add(2, false, nullptr, nullptr, false, find);
    verify(repeated.flags(0) == 0, "repeated buildup add does not leak filter");
    repeated.add(4, true, nullptr, nullptr, false, find);
    repeated.add(6, true, nullptr, nullptr, false, find);
    verify(repeated.flags(0) == PH_ADJ_FILTER, "multiple buildup providers request filter");
    repeated.add(4, false, nullptr, nullptr, false, find);
    verify(repeated.flags(0) == PH_ADJ_FILTER, "other buildup provider keeps filter");
    repeated.add(6, false, nullptr, nullptr, false, find);
    verify(repeated.flags(0) == 0, "removing last buildup provider clears filter");
    verify(repeated.flags(5) == 0, "implicit default rule has no flags");
    verify(repeated.test(5, 10, true, true) == 1, "implicit default rule allows all");

    ProviderRules cleared;
    cleared.add(1, false, "A", "B", true, find);
    cleared.add(10, true, nullptr, nullptr, false, find);
    verify(cleared.flags(1) == (PH_ADJ_FILTER | PH_ADJ_VETO), "rules active before clear");
    cleared.clear();
    verify(cleared.flags(0) == 0, "clear resets global buildup filter");
    verify(cleared.flags(1) == 0, "clear resets target flags");
    verify(cleared.flags(10) == 0, "clear resets provider rule flags");
    verify(cleared.test(1, 10, true, true) == 1, "clear resets test and construction rules");
    cleared.add(3, true, nullptr, nullptr, false, find);
    verify(cleared.flags(0) == PH_ADJ_FILTER, "rules can be added after clear");
    cleared.add(3, false, nullptr, nullptr, false, find);
    verify(cleared.flags(0) == 0, "buildup counter is correct after clear");

    ExtraRules extras;
    extras.addUnit(10, true);
    extras.addUnit(20, false);
    extras.addTarget(1, ProviderRules::parse("A", find), ProviderRules::parse("C", find), 3);
    verify(extras.accepts(1, 10, true), "extras accepts allowed owned unit");
    verify(!extras.accepts(1, 20, false), "extras rejects non-ally unit");
    verify(extras.accepts(1, 10, false), "extras accepts allowed ally unit");
    verify(extras.distance(1) == 3, "extras reports prohibit distance");
    verify(extras.distance(2) == 0, "extras defaults missing distance to zero");
}
