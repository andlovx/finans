import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Page {
    id: page
    background: Rectangle { color: Theme.table }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 40, 600)
        height: Math.min(parent.height - 40, 560)
        radius: 6
        color: Theme.paper

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 10

            Text { text: qsTr("Lobby"); font.pixelSize: 30; font.bold: true; color: Theme.navy }
            Text {
                visible: GameController.hostingLan
                text: qsTr("Others can join on port %1.").arg(GameController.serverPort)
                color: Theme.ink
            }
            Text { text: GameController.status; color: "#7a3010"; wrapMode: Text.WordWrap; Layout.fillWidth: true }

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
                    Text { text: modelData.name; font.pixelSize: 18; color: Theme.ink }
                    Text {
                        text: !modelData.ai ? "" : modelData.level ? qsTr("(computer, %1)").arg(GameController.aiLevelName(modelData.level).toLowerCase())
                                                                   : qsTr("(computer)")
                        color: "#7a6a55"
                    }
                }
            }

            RowLayout {
                FinansButton {
                    text: qsTr("Leave")
                    tint: "#6b5b47"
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
