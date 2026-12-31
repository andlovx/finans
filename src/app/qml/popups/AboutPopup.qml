// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// About Finans, from the version in the corner of the main menu and from the
// game menu: what it is, its licence and home, and the versions to give in a
// bug report (Copy puts them on the clipboard, in English).
FinansDialog {
    id: popup
    readonly property var info: GameController.aboutInfo()

    closable: true
    width: Math.min(520, (parent ? parent.width : 520) - 40)
    icon: "qrc:/finans/icon/finans.png"
    title: "Finans"
    subtitle: qsTr("Version %1").arg(popup.info.version)
    accent: Theme.accent

    Text {
        Layout.fillWidth: true
        text: qsTr("A digital version of Finans, the classic Swedish board game.")
        wrapMode: Text.WordWrap
        color: Theme.surfaceText
        font.pixelSize: 15
    }
    Text {
        Layout.fillWidth: true
        Layout.topMargin: 4
        text: qsTr("© 2026 The Finans contributors. Free software under the GNU General Public License, version 3 or later.")
        wrapMode: Text.WordWrap
        color: Theme.surfaceTextDim
        font.pixelSize: 13
    }
    Text {
        Layout.fillWidth: true
        text: "<a href=\"https://github.com/andlovx/finans\">github.com/andlovx/finans</a>"
        textFormat: Text.StyledText
        linkColor: Qt.lighter(Theme.accent, 1.3)
        color: Theme.surfaceText
        font.pixelSize: 13
        onLinkActivated: link => Qt.openUrlExternally(link)
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    // The versions: one row each.
    GridLayout {
        Layout.fillWidth: true
        Layout.topMargin: 10
        columns: 2
        columnSpacing: 14
        rowSpacing: 4
        Repeater {
            model: [qsTr("Qt"), qsTr("System"), qsTr("Processor"), qsTr("Built for"), qsTr("Network protocol"),
                    qsTr("Save files")]
            delegate: Text {
                required property var modelData
                required property int index
                // The name in the first column, the value in the second.
                Layout.row: index
                Layout.column: 0
                text: modelData
                color: Theme.surfaceTextDim
                font.pixelSize: 13
            }
        }
        Repeater {
            model: [popup.info.qt, popup.info.system, popup.info.cpu, popup.info.build,
                    popup.info.protocol, popup.info.saveFile]
            delegate: Text {
                required property var modelData
                required property int index
                Layout.row: index
                Layout.column: 1
                Layout.fillWidth: true
                text: modelData
                wrapMode: Text.WrapAnywhere
                color: Theme.surfaceText
                font.pixelSize: 13
                font.family: "monospace"
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 14
        spacing: 10
        FinansButton {
            text: qsTr("Copy")
            onClicked: GameController.copyAboutInfo()
        }
        Item { Layout.fillWidth: true }
        FinansButton {
            text: qsTr("Close")
            tint: Theme.buttonNeutral
            onClicked: popup.close()
        }
    }
}
