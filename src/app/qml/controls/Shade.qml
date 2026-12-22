// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The darkening behind a popup, faded in and out with ease-in/ease-out.
// Used over the board (BoardView.dimmed) and, for modal popups, over the
// whole window as their Overlay.modal: Qt fades that one by its opacity too.
// Shades over the window are counted in Shades, so that the board's shade
// can stand aside while one shows.
Rectangle {
    id: shade
    property bool overWindow: true
    color: Qt.rgba(0, 0, 0, 0.66)
    // Over the window, it comes at once while another shows or just went
    // (Shades).
    Behavior on opacity {
        enabled: !(shade.overWindow && !shade.counted && (Shades.overWindow > 0 || Shades.justGone))
        NumberAnimation { duration: 300; easing.type: Easing.InOutCubic }
    }

    // Counted from half-way in to half-way out: the board's shade fades the
    // other way at the same time. Not before its opacity is first set: Qt
    // makes a popup's shade dark and then clear before it fades in, which is
    // not one going.
    readonly property bool counted: overWindow && set && visible && opacity > 0.5
    property bool set: false
    onOpacityChanged: set = true
    property bool wasCounted: false
    onCountedChanged: {
        Shades.overWindow += counted ? 1 : -1
        wasCounted = counted
        if (!counted)
            Shades.gone()
    }
    Component.onDestruction: if (wasCounted) { Shades.overWindow -= 1; Shades.gone() }
}
