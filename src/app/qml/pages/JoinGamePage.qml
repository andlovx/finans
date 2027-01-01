// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Item {
    id: page

    // The game found on the network that the server and port name, if any,
    // and the pieces its players have.
    readonly property var chosen: {
        const found = GameController.discoveredServers
        for (let i = 0; i < found.length; ++i) {
            if (found[i].host === host.text && found[i].port === portBox.value)
                return found[i]
        }
        return null
    }
    readonly property var taken: chosen && chosen.markers ? chosen.markers : []
    // Another player has the piece chosen: the first free one instead.
    onTakenChanged: {
        if (taken.indexOf(markerBox.currentValue) < 0)
            return
        const all = GameController.markers
        for (let i = 0; i < all.length; ++i) {
            if (taken.indexOf(all[i].id) < 0) {
                markerBox.currentIndex = i
                return
            }
        }
    }

    Component.onCompleted: GameController.refreshServers()
    Timer { interval: 3000; running: true; repeat: true; onTriggered: GameController.refreshServers() }

    // Blue, as the menu's LAN buttons.
    PageCard {
        id: card
        accent: Theme.dividendBlue
        cardWidth: 640
        cardHeight: 600

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: card.padding
            spacing: 10

            Text { text: qsTr("Join a LAN game"); font.pixelSize: 30; font.bold: true; color: Theme.surfaceText }
            Rectangle {
                Layout.fillWidth: true
                Layout.bottomMargin: 4
                implicitHeight: 2
                color: Theme.dividendBlue
            }
            Text { text: qsTr("Games found on the local network:"); color: Theme.surfaceText }

            ListView {
                id: servers
                Layout.fillWidth: true
                Layout.preferredHeight: 180
                // A phone has no room to spare: the list takes what is left.
                Layout.fillHeight: Theme.phone
                Layout.minimumHeight: 60
                clip: true
                model: GameController.discoveredServers
                spacing: 4
                // A game: its name and address, and the pieces at its table.
                // The one the server and port name is marked in blue.
                delegate: ItemDelegate {
                    id: game
                    required property var modelData
                    readonly property bool picked: modelData.host === host.text && modelData.port === portBox.value
                    width: ListView.view.width
                    text: qsTr("%1 — %2:%3 (%4%5)")
                          .arg(modelData.name).arg(modelData.host).arg(modelData.port)
                          .arg(modelData.players === 1 ? qsTr("1 player") : qsTr("%1 players").arg(modelData.players))
                          .arg(modelData.started ? qsTr(", started") : "")
                    onClicked: { host.text = modelData.host; portBox.value = modelData.port }
                    background: Rectangle {
                        radius: 6
                        color: game.picked ? Qt.rgba(Theme.dividendBlue.r, Theme.dividendBlue.g, Theme.dividendBlue.b, 0.35)
                             : game.hovered ? Theme.surfaceHover : Theme.surfaceRaised
                        border.color: game.picked ? Theme.dividendBlue : "transparent"
                        border.width: 2
                    }
                    contentItem: RowLayout {
                        spacing: 10
                        Text {
                            Layout.fillWidth: true
                            text: game.text
                            elide: Text.ElideRight
                            color: Theme.surfaceText
                            font.pixelSize: 15
                        }
                        Repeater {
                            model: game.modelData.markers || []
                            Image {
                                required property var modelData
                                source: GameController.markerSource(modelData)
                                sourceSize: Qt.size(40, 22)
                            }
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    visible: servers.count === 0
                    text: qsTr("Searching...")
                    color: Theme.surfaceTextDim
                }
            }

            // On a phone held sideways, two fields to a row.
            GridLayout {
                columns: Theme.phone && page.width > page.height ? 4 : 2
                columnSpacing: 10
                Text { text: qsTr("Server:"); color: Theme.surfaceText; font.pixelSize: 15 }
                FinansTextField { id: host; Layout.fillWidth: true; placeholderText: "192.168.1.10" }
                Text { text: qsTr("Port:"); color: Theme.surfaceText; font.pixelSize: 15 }
                FinansSpinBox { id: portBox; from: 1024; to: 65535; value: 45454; editable: true }
                Text { text: qsTr("Your name:"); color: Theme.surfaceText; font.pixelSize: 15 }
                FinansTextField { id: nameField; Layout.fillWidth: true; text: qsTr("Player") }
                Text { text: qsTr("Marker:"); color: Theme.surfaceText; font.pixelSize: 15 }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Image {
                        source: markerBox.currentValue ? GameController.markerSource(markerBox.currentValue) : ""
                        sourceSize: Qt.size(61, 34)
                        Layout.preferredWidth: 61
                        Layout.preferredHeight: 34
                    }
                    FinansComboBox {
                        id: markerBox
                        Layout.fillWidth: true
                        model: GameController.markers
                        textRole: "label"
                        valueRole: "id"
                        // Pieces the players of the chosen game have are greyed out.
                        delegate: FinansComboDelegate {
                            required property var modelData
                            combo: markerBox
                            enabled: page.taken.indexOf(modelData.id) < 0
                        }
                    }
                }
            }

            Item { visible: !Theme.phone; Layout.fillHeight: true }
            RowLayout {
                FinansButton { text: qsTr("Back"); tint: Theme.buttonNeutral; onClicked: page.StackView.view.pop() }
                Item { Layout.fillWidth: true }
                FinansButton {
                    text: qsTr("Join")
                    tint: Theme.dividendBlue
                    enabled: host.text.length > 0
                    onClicked: {
                        GameController.joinGame(host.text, portBox.value, nameField.text, markerBox.currentValue)
                        page.StackView.view.push(Qt.resolvedUrl("LobbyPage.qml"))
                    }
                }
            }
        }
    }
}
