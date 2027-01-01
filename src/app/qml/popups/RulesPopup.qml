// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The rule sheet over the game: F1 or the game menu. From the menu the rules
// open in a window of their own, RulesWindow; on Android this popup, over
// the menu.
FinansDialog {
    id: popup

    function toggle() {
        if (visible)
            close()
        else
            open()
    }

    width: Math.min(760, parent ? parent.width - 60 : 760)
    height: parent ? parent.height - 60 : 700
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    title: qsTr("Rules")
    icon: "qrc:/finans/icon/finans.png"
    accent: Theme.accent
    closable: true
    opaque: true // a lot of text to read
    actions: SearchButton {
        active: rulesText.searching
        onClicked: rulesText.toggleSearch()
    }

    RulesText {
        id: rulesText
        Layout.fillWidth: true
        Layout.fillHeight: true
        shown: popup.visible
    }
}
