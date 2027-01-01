// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The saved games, newest first: each played on at this computer, or hosted
// on the network, where the players who were elsewhere join under their
// own names. A save is deleted after a question.
Item {
    id: page
    // Too narrow for a save's buttons beside it: a phone.
    readonly property bool narrow: width < 600

    Component.onCompleted: GameController.refreshSavedGames()

    PageCard {
        id: card
        cardWidth: 720
        cardHeight: 640

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: card.padding
            spacing: 12

            Text {
                text: qsTr("Saved games")
                font.pixelSize: 30
                font.bold: true
                color: Theme.surfaceText
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.surfaceText
                text: qsTr("Play a saved game on at this computer, or host it on the network: there the other players join under the names they had.")
            }
            // Why the last game picked could not be loaded.
            Text {
                id: problem
                Layout.fillWidth: true
                visible: text !== ""
                wrapMode: Text.WordWrap
                color: Theme.surfaceNegative
            }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 8
                model: GameController.savedGames
                ScrollBar.vertical: ScrollBar {}

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 40
                    visible: list.count === 0
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("No saved games yet. Save a game from the menu during the game.")
                    color: Theme.surfaceTextDim
                    font.pixelSize: 15
                }

                delegate: Rectangle {
                    id: row
                    required property var modelData
                    width: ListView.view.width - 12
                    height: rowLayout.implicitHeight + 20
                    radius: 10
                    color: Qt.rgba(1, 1, 1, 0.04)
                    border.color: Theme.surfaceBorder

                    // The buttons beside the save, or on a narrow page below it.
                    GridLayout {
                        id: rowLayout
                        anchors.fill: parent
                        anchors.margins: 10
                        columns: page.narrow ? 1 : 2
                        columnSpacing: 10
                        rowSpacing: 8

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Text {
                                Layout.fillWidth: true
                                text: row.modelData.name
                                font.pixelSize: 17
                                font.bold: true
                                color: Theme.surfaceText
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("%1 · turn %2").arg(row.modelData.saved).arg(row.modelData.turn)
                                font.pixelSize: 13
                                color: Theme.surfaceTextDim
                                elide: Text.ElideRight
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 10
                                Repeater {
                                    model: row.modelData.players
                                    Row {
                                        required property var modelData
                                        spacing: 4
                                        Image {
                                            anchors.verticalCenter: parent.verticalCenter
                                            source: GameController.markerSource(modelData.marker)
                                            sourceSize: Qt.size(36, 20)
                                        }
                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: modelData.ai ? qsTr("%1 (computer)").arg(modelData.name) : modelData.name
                                            font.pixelSize: 13
                                            color: Theme.surfaceText
                                        }
                                    }
                                }
                            }
                        }
                        RowLayout {
                            Layout.alignment: Qt.AlignRight
                            spacing: 10
                            FinansButton {
                                text: qsTr("Play")
                                onClicked: problem.text = GameController.loadSavedGame(row.modelData.file, false, 0) ? "" : GameController.status
                            }
                            FinansButton {
                                text: qsTr("Host")
                                tint: Theme.dividendBlue
                                onClicked: {
                                    if (GameController.loadSavedGame(row.modelData.file, true, port.value)) {
                                        problem.text = ""
                                        page.StackView.view.push(Qt.resolvedUrl("LobbyPage.qml"))
                                    } else {
                                        problem.text = GameController.status
                                    }
                                }
                            }
                            // Deletes the save, after a question: a square FinansButton, red under the mouse.
                            FinansButton {
                                implicitWidth: implicitHeight
                                padding: 0
                                text: Theme.cross
                                tint: Theme.buttonNeutral
                                hoverTint: Theme.bankRed
                                downTint: Qt.darker(Theme.bankRed, 1.25)
                                onClicked: {
                                    deleteDialog.file = row.modelData.file
                                    deleteDialog.title = qsTr("Delete “%1”?").arg(row.modelData.name)
                                    deleteDialog.open()
                                }
                            }
                        }
                    }
                }
            }

            // On a narrow page the port above Back.
            GridLayout {
                columnSpacing: 8
                FinansButton {
                    Layout.row: page.narrow ? 1 : 0
                    Layout.column: 0
                    text: qsTr("Back"); tint: Theme.buttonNeutral; onClicked: page.StackView.view.pop()
                }
                Item { visible: !page.narrow; Layout.row: 0; Layout.column: 1; Layout.fillWidth: true }
                Text {
                    Layout.row: 0
                    Layout.column: page.narrow ? 0 : 2
                    text: qsTr("Port for hosting:"); color: Theme.surfaceText; font.pixelSize: 15
                }
                FinansSpinBox {
                    id: port
                    Layout.row: 0
                    Layout.column: page.narrow ? 1 : 3
                    from: 1024; to: 65535; value: 45454; editable: true
                }
            }
        }
    }

    ConfirmDialog {
        id: deleteDialog
        property string file
        onAccepted: GameController.deleteSavedGame(file)
    }
}
