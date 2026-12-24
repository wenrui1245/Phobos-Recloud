// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cinema.h>
#include "yrpp_services.hpp"

// Phobos-Mix Ext/TAction/Body.cpp: native message processing runs whenever
// the optional cinematic service declines the subtitle.
namespace PhobosCinema {
struct Bridge {
    const YR_CinemaV1* peer{};
    YR_TextActionV1 route{};
};
inline int32_t __cdecl Show(void* state, uint32_t now, int32_t locked, const wchar_t* text)
{
    const auto* peer = static_cast<const Bridge*>(state)->peer;
    return peer && peer->show_subtitle && peer->show_subtitle(peer->state, now, locked, text);
}
inline int32_t Publish(Bridge& bridge, const YR_ServicesV1* registry)
{
    bridge.route = {sizeof(bridge.route), &bridge, Show};
    return registry->publish(registry->context, YR_TEXT_ACTION_SERVICE, 1, &bridge.route, sizeof(bridge.route));
}
inline void Connect(Bridge& bridge, const YR_ServicesV1* registry)
{
    bridge.peer = YRpp::FindV1<YR_CinemaV1>(registry, YR_CINEMA_SERVICE);
}
}
