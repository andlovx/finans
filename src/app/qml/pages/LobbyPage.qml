// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Item {
    id: page

    DialogBackground {
        anchors.centerIn: parent
        opaque: true // on the see-through menu window
        CardShadow {}
        width: Math.min(parent.width - 40, 600)
        height: Math.min(parent.height - 40, 560)

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.dialogPadding
            spacing: 10

            Text { text: qsTr("Lobby"); font.pixelSize: 30; font.bold: true; color: Theme.surfaceText }
            Text {
                visible: GameController.hostingLan
                text: qsTr("Others can join on port %1.").arg(GameController.serverPort)
                color: Theme.surfaceText
            }
            Text { text: GameController.status; color: Qt.lighter(Theme.accent, 1.3); wrapMode: Text.WordWrap; Layout.fillWidth: true }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                model: GameController.lobbySeats
                delegate: RowLayout {
                    required property var modelData
                    spacing: 10
                    Image { source: GameController.markerSource(modelData.marker); sourceSize: Qt.size(55, 31) }
                    Text { text: modelData.name; font.pixelSize: 18; color: Theme.surfaceText }
                    Text {
                        text: !modelData.ai ? "" : modelData.level ? qsTr("(computer, %1)").arg(GameController.aiLevelName(modelData.level).toLowerCase())
                                                                   : qsTr("(computer)")
                        color: Theme.surfaceTextDim
                    }
                }
            }

            RowLayout {
                FinansButton {
                    text: qsTr("Leave")
                    tint: Theme.buttonNeutral
                    onClicked: { GameController.leaveGame(); page.StackView.view.pop(null) }
                }
                Item { Layout.fillWidth: true }
                FinansButton {
                    visible: GameController.isHost
                    text: qsTr("Start game")
                    enabled: GameController.lobbySeats.length >= 2
                    onClicked: GameController.startGame()
                }
            }
        }
    }
}
