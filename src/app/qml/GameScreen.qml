import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Page {
    id: screen
    background: Rectangle { color: Theme.table }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        BoardView {
            id: boardView
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Camera toolbar
            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: 10
                radius: 6
                color: "#cc1b1b1b"
                width: cameraRow.implicitWidth + 12
                height: cameraRow.implicitHeight + 8
                RowLayout {
                    id: cameraRow
                    anchors.centerIn: parent
                    spacing: 2
                    Repeater {
                        model: [
                            { mode: "overview", text: qsTr("Overview"), key: "1" },
                            { mode: "follow", text: qsTr("Follow"), key: "2" },
                            { mode: "director", text: qsTr("Director"), key: "3" },
                            { mode: "free", text: qsTr("Free"), key: "4" }
                        ]
                        ToolButton {
                            required property var modelData
                            text: modelData.text
                            checkable: true
                            checked: boardView.mode === modelData.mode
                            onClicked: boardView.setMode(modelData.mode)
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Shortcut: %1").arg(modelData.key)
                            palette.buttonText: "white"
                        }
                    }
                    ToolSeparator {}
                    ToolButton {
                        text: qsTr("Tilt")
                        checkable: true
                        checked: boardView.tilt
                        onClicked: boardView.tilt = !boardView.tilt
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Shortcut: T")
                        palette.buttonText: "white"
                    }
                    ToolSeparator {}
                    ToolButton {
                        text: qsTr("Menu")
                        palette.buttonText: "white"
                        onClicked: leaveDialog.open()
                    }
                }
            }
        }

        SidePanel {
            Layout.preferredWidth: 340
            Layout.fillHeight: true
        }
    }

    Shortcut { sequence: "1"; onActivated: boardView.setMode("overview") }
    Shortcut { sequence: "2"; onActivated: boardView.setMode("follow") }
    Shortcut { sequence: "3"; onActivated: boardView.setMode("director") }
    Shortcut { sequence: "4"; onActivated: boardView.setMode("free") }
    Shortcut { sequence: "T"; onActivated: boardView.tilt = !boardView.tilt }
    Shortcut { sequence: "+"; onActivated: boardView.zoomBy(1.25, boardView.width / 2, boardView.height / 2) }
    Shortcut { sequence: "-"; onActivated: boardView.zoomBy(0.8, boardView.width / 2, boardView.height / 2) }
    Shortcut { sequence: "Space"; onActivated: if (GameController.localTurn && GameController.phase === "awaitRoll") GameController.rollDice() }

    CardPopup { id: cardPopup }
    Connections {
        target: GameController
        function onCardDrawn(playerId, deck, title, text) {
            const p = GameController.players[playerId]
            cardPopup.showCard(deck, title, text, p ? p.name : "")
        }
    }

    Dialog {
        id: leaveDialog
        anchors.centerIn: parent
        title: qsTr("Leave the game?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: {
            GameController.leaveGame()
            screen.StackView.view.replace(null, Qt.resolvedUrl("MainMenu.qml"))
        }
    }

    Rectangle {
        anchors.centerIn: parent
        visible: GameController.phase === "gameOver"
        width: 420
        height: 160
        radius: 10
        color: Theme.paper
        border.color: Theme.accent
        border.width: 4
        Column {
            anchors.centerIn: parent
            spacing: 12
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("%1 wins!").arg(GameController.players[GameController.winnerId] ? GameController.players[GameController.winnerId].name : "")
                font.pixelSize: 30
                font.bold: true
                color: Theme.accent
            }
            FinansButton {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Back to menu")
                onClicked: {
                    GameController.leaveGame()
                    screen.StackView.view.replace(null, Qt.resolvedUrl("MainMenu.qml"))
                }
            }
        }
    }
}
