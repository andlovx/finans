// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Singleton
import QtQuick

// How many shades over the whole window are showing (see Shade). While one
// is, the board's own shade stands aside, so that two popups do not darken
// the board twice.
//
// Qt takes a modal popup's shade away at once when it closes. A shade that
// comes while another shows, or just after one went (one dialog giving way
// to the next), comes at once too, so that the window does not light up
// in between.
QtObject {
    id: shades
    property int overWindow: 0
    property bool justGone: false
    function gone() {
        justGone = true
        goneTimer.restart()
    }
    property Timer goneTimer: Timer {
        interval: 100
        onTriggered: shades.justGone = false
    }
}
