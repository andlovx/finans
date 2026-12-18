// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// The rule sheet in a window of its own, opened from the menu window (the
// button or F1), which is too small to hold it. Over the game the rules are
// a popup, RulesPopup.
FinansWindow {
    id: rulesWindow

    function toggle() {
        if (visible) {
            close()
        } else {
            show()
            raise()
            requestActivate()
        }
    }

    // A window of its own, not one that follows the hidden game window.
    transientParent: null
    title: qsTr("Rules") + " – Finans"
    width: 760
    height: Math.min(860, Screen.desktopAvailableHeight - 80)
    color: Qt.rgba(Theme.surface.r, Theme.surface.g, Theme.surface.b, 1)

    RulesText {
        anchors.fill: parent
        anchors.margins: Theme.dialogPadding
        shown: rulesWindow.visible
        focus: true
        Keys.onEscapePressed: rulesWindow.close()
    }
}
