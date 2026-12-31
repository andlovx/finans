// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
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

    // A header as a dialog's (FinansDialog), with the search button.
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.dialogPadding
        anchors.topMargin: Theme.dialogPadding - 4
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Image {
                source: "qrc:/finans/icon/finans.png"
                sourceSize: Qt.size(40, 40)
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Rules")
                font.pixelSize: 19
                font.bold: true
                color: Theme.surfaceText
            }
            SearchButton {
                Layout.topMargin: -6
                active: rulesText.searching
                onClicked: rulesText.toggleSearch()
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: 12
            Layout.bottomMargin: 14
            height: 2
            color: Theme.accent
        }
        RulesText {
            id: rulesText
            Layout.fillWidth: true
            Layout.fillHeight: true
            shown: rulesWindow.visible
            focus: true
            Keys.onEscapePressed: rulesWindow.close()
        }
    }
}
