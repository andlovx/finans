// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// The printed rule sheet, in the current language, to scroll through. Read
// when `shown` turns true, and again when the language changes while shown.
// In the rules popup (over the game) and the rules window (from the menu).
ScrollView {
    id: scroll
    property bool shown: false
    property string rules

    onShownChanged: if (shown) rules = GameController.rulesText()
    Connections {
        target: GameController
        enabled: scroll.shown
        function onLanguageChanged() { scroll.rules = GameController.rulesText() }
    }

    contentWidth: availableWidth
    clip: true

    TextEdit {
        width: scroll.availableWidth
        rightPadding: scroll.ScrollBar.vertical.visible ? 14 : 0
        readOnly: true
        selectByMouse: true
        wrapMode: TextEdit.Wrap
        textFormat: TextEdit.RichText
        text: scroll.rules
        color: Theme.surfaceText
        selectionColor: Theme.surfaceSelected
        font.pixelSize: 14
    }
}
