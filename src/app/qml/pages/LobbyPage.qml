// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Item {
    id: page
    // Too narrow for a seat's name and state side by side: a phone.
    readonly property bool narrow: width < 600

    // Leave, and back to the menu: also Android's Back.
    function back() {
        GameController.leaveGame()
        StackView.view.pop(null)
    }

    PageCard {
        id: card
        cardWidth: 600
        cardHeight: 560

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: card.padding
            spacing: 10

            Text { text: qsTr("Lobby"); font.pixelSize: 30; font.bold: true; color: Theme.surfaceText }
            Text {
                visible: GameController.hostingLan
                text: qsTr("Others can join on port %1.").arg(GameController.serverPort)
                color: Theme.surfaceText
            }
            // A saved game: its players sit down again under their own names.
            Text {
                visible: GameController.lobbyResumed
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.surfaceText
                text: GameController.isHost
                      ? qsTr("A saved game. The other players join under the names they had. A seat still empty when the game starts is played by the computer.")
                      : qsTr("A saved game. Join under the name you had in it.")
            }
            // A save this computer did not see made, of a game it was at.
            Text {
                visible: GameController.saveAltered
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                font.bold: true
                color: Theme.surfaceNegative
                text: qsTr("This save was not made while you were at the table: it may have been changed.")
            }
            Text { text: GameController.status; color: Qt.lighter(Theme.accent, 1.3); wrapMode: Text.WordWrap; Layout.fillWidth: true }

            ListView {
                id: seatList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                model: GameController.lobbySeats
                // The pieces the players have, by seat; each one goes to one player only.
                readonly property var usedMarkers: GameController.lobbySeats.map(s => s.marker)
                delegate: RowLayout {
                    id: seatRow
                    required property var modelData
                    required property int index
                    // A saved game's seat whose player has not joined yet.
                    readonly property bool empty: GameController.lobbyResumed && !modelData.ai && modelData.clientId < 0
                    width: ListView.view.width
                    spacing: 10
                    Image { source: GameController.markerSource(modelData.marker); sourceSize: Qt.size(55, 31) }
                    // The state after the name, or on a narrow page below it.
                    GridLayout {
                        Layout.fillWidth: true
                        columns: page.narrow ? 1 : 3
                        columnSpacing: 10
                        rowSpacing: 0
                        Text {
                            Layout.fillWidth: page.narrow
                            text: seatRow.modelData.name
                            elide: Text.ElideRight
                            font.pixelSize: 18
                            color: Theme.surfaceText
                        }
                        Text {
                            visible: text !== ""
                            text: seatRow.empty ? qsTr("(waiting)")
                                : !seatRow.modelData.ai ? "" : seatRow.modelData.level ? qsTr("(computer, %1)").arg(GameController.aiLevelName(seatRow.modelData.level).toLowerCase())
                                                                                       : qsTr("(computer)")
                            color: Theme.surfaceTextDim
                        }
                        Item { visible: !page.narrow; Layout.fillWidth: true }
                    }
                    // This computer's players, and the host's computer players,
                    // may take a piece no one has.
                    FinansComboBox {
                        id: markerBox
                        visible: seatRow.modelData.canChange
                        Layout.preferredWidth: page.narrow ? 130 : 170
                        model: GameController.markers
                        textRole: "label"
                        valueRole: "id"
                        // indexOfValue() is not bound to the model: look again once it has entries.
                        currentIndex: count > 0 ? indexOfValue(seatRow.modelData.marker) : -1
                        onActivated: GameController.changeMarker(seatRow.index, currentValue)
                        // Pieces other players have are greyed out.
                        delegate: FinansComboDelegate {
                            required property var modelData
                            combo: markerBox
                            enabled: {
                                const at = seatList.usedMarkers.indexOf(modelData.id)
                                return at < 0 || at === seatRow.index
                            }
                        }
                    }
                    FinansButton {
                        // Only a seat whose key is here (see GameRecords).
                        visible: seatRow.empty && GameController.isHost && modelData.keyHere
                        text: qsTr("Play here")
                        onClicked: GameController.takeSeat(modelData.name)
                    }
                }
            }

            RowLayout {
                FinansButton {
                    text: qsTr("Leave")
                    tint: Theme.buttonNeutral
                    onClicked: page.back()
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
