// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
inline unsigned EscapeFlags(bool crew,bool passenger,bool occupant) {
    return (crew?1u:0u)|(passenger?2u:0u)|(occupant?4u:0u);
}
