// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The printed rule sheet, in the current language. Opened from the main
// menu, the game menu or with F1.
FinansDialog {
    id: popup
    property string rules

    function toggle() {
        if (visible) {
            close()
        } else {
            rules = GameController.rulesText()
            open()
        }
    }

    Connections {
        target: GameController
        enabled: popup.visible
        function onLanguageChanged() { popup.rules = GameController.rulesText() }
    }

    width: Math.min(760, parent ? parent.width - 60 : 760)
    height: parent ? parent.height - 60 : 700
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    title: qsTr("Rules")
    closable: true
    opaque: true // a lot of text to read

    ScrollView {
        id: scroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true

        TextEdit {
            width: scroll.availableWidth
            rightPadding: scroll.ScrollBar.vertical.visible ? 14 : 0
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.Wrap
            textFormat: TextEdit.RichText
            text: popup.rules
            color: Theme.surfaceText
            selectionColor: Theme.surfaceSelected
            font.pixelSize: 14
        }
    }
}
