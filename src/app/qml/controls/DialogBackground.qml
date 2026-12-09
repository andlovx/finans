// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The frame of every dialog and panel: a dark, slightly see-through surface
// with rounded corners and a border, as on the player's assets. `accent`
// colours the border (a player's colour, or the accent for the winner) and
// makes it wide.
// See "Dialogs" in docs/DEVELOPMENT.md.
Rectangle {
    property color accent: Theme.surfaceBorder
    property bool opaque: false // nearly opaque, for long text
    radius: 10
    color: opaque ? Qt.rgba(Theme.surface.r, Theme.surface.g, Theme.surface.b, 0.98) : Theme.surface
    border.color: accent
    // A coloured border is wide; the plain one is a thin edge, which over a
    // shaded board would otherwise read as a light halo.
    border.width: Qt.colorEqual(accent, Theme.surfaceBorder) ? 1 : 3
}
