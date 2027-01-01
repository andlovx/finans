// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Item {
    id: page
    property bool lan: false
    // Too narrow for a seat in one row: a phone.
    readonly property bool narrow: width < 600

    ListModel { id: seats }

    // The marker of each seat, in order; each piece goes to one player only.
    property var usedMarkers: []
    function updateUsed() {
        const l = []
        for (let i = 0; i < seats.count; ++i)
            l.push(seats.get(i).marker)
        usedMarkers = l
    }
    Connections {
        target: seats
        function onDataChanged() { page.updateUsed() }
        function onRowsInserted() { page.updateUsed() }
        function onRowsRemoved() { page.updateUsed() }
    }
    // Seat `seat` takes `marker`; a player who had it gets the seat's old one.
    function pickMarker(seat, marker) {
        const old = seats.get(seat).marker
        const other = usedMarkers.indexOf(marker)
        if (other >= 0 && other !== seat)
            seats.setProperty(other, "marker", old)
        seats.setProperty(seat, "marker", marker)
    }

    function freeMarker() {
        const all = GameController.markers
        for (let i = 0; i < all.length; ++i) {
            let used = false
            for (let j = 0; j < seats.count; ++j)
                used = used || seats.get(j).marker === all[i].id
            if (!used)
                return all[i].id
        }
        return all[0].id
    }

    function addSeat(ai) {
        if (seats.count >= 6)
            return
        const n = seats.count + 1
        seats.append({ name: ai ? qsTr("Computer %1").arg(n) : qsTr("Player %1").arg(n),
                       marker: freeMarker(), ai: ai, level: GameController.defaultAiLevel })
    }

    Component.onCompleted: {
        addSeat(false)
        addSeat(true)
    }

    PageCard {
        id: card
        cardWidth: 720
        cardHeight: 640

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: card.padding
            spacing: 12

            Text {
                text: page.lan ? qsTr("Host a LAN game") : qsTr("New local game")
                font.pixelSize: 30
                font.bold: true
                color: Theme.surfaceText
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.surfaceText
                text: page.lan
                      ? qsTr("Add the players sitting at this computer and any computer players. Others join over the network from their own computers.")
                      : qsTr("Players take turns at this computer. Computer players move on their own.")
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: seats
                delegate: RowLayout {
                    id: seatRow
                    required property int index
                    required property string name
                    required property string marker
                    required property bool ai
                    required property string level
                    width: ListView.view.width
                    spacing: 8

                    Image {
                        source: GameController.markerSource(seatRow.marker)
                        sourceSize: Qt.size(61, 34)
                        Layout.preferredWidth: 61
                        Layout.preferredHeight: 34
                        Layout.alignment: Qt.AlignTop
                    }
                    // The name, piece, kind and level: in a row, or on a
                    // narrow page in two.
                    GridLayout {
                        Layout.fillWidth: true
                        columns: page.narrow ? 2 : 4
                        columnSpacing: 8
                        rowSpacing: 6
                        FinansTextField {
                            Layout.fillWidth: true
                            Layout.preferredWidth: page.narrow ? 100 : -1
                            text: seatRow.name
                            onTextEdited: seats.setProperty(seatRow.index, "name", text)
                        }
                        FinansComboBox {
                            id: markerBox
                            Layout.fillWidth: page.narrow
                            Layout.preferredWidth: page.narrow ? 100 : 170
                            model: GameController.markers
                            textRole: "label"
                            valueRole: "id"
                            // indexOfValue() is not bound to the model: look again once it has entries.
                            currentIndex: count > 0 ? indexOfValue(seatRow.marker) : -1
                            onActivated: page.pickMarker(seatRow.index, currentValue)
                            // Pieces other players have are greyed out.
                            delegate: FinansComboDelegate {
                                required property var modelData
                                combo: markerBox
                                enabled: {
                                    const at = page.usedMarkers.indexOf(modelData.id)
                                    return at < 0 || at === seatRow.index
                                }
                            }
                        }
                        FinansComboBox {
                            Layout.fillWidth: page.narrow
                            Layout.preferredWidth: page.narrow ? 100 : 130
                            model: [qsTr("Human"), qsTr("Computer")]
                            currentIndex: seatRow.ai ? 1 : 0
                            onActivated: seats.setProperty(seatRow.index, "ai", currentIndex === 1)
                        }
                        // How well the computer plays; kept while switching to human and back.
                        FinansComboBox {
                            Layout.fillWidth: page.narrow
                            Layout.preferredWidth: page.narrow ? 100 : 110
                            opacity: seatRow.ai ? 1 : 0
                            enabled: seatRow.ai
                            model: GameController.aiLevels
                            textRole: "label"
                            valueRole: "id"
                            currentIndex: count > 0 ? indexOfValue(seatRow.level) : -1
                            onActivated: seats.setProperty(seatRow.index, "level", currentValue)
                        }
                    }
                    // Removes the seat: a square FinansButton, red under the mouse.
                    FinansButton {
                        implicitWidth: implicitHeight
                        padding: 0
                        text: Theme.cross
                        tint: Theme.buttonNeutral
                        hoverTint: Theme.bankRed
                        downTint: Qt.darker(Theme.bankRed, 1.25)
                        Layout.alignment: Qt.AlignTop
                        enabled: seats.count > 1
                        onClicked: seats.remove(seatRow.index)
                    }
                }
            }

            // The port below the buttons on a narrow page.
            GridLayout {
                columns: page.narrow ? 2 : 5
                columnSpacing: 8
                FinansButton { text: qsTr("Add player"); enabled: seats.count < 6; onClicked: page.addSeat(false) }
                FinansButton { text: qsTr("Add computer"); enabled: seats.count < 6; tint: Theme.arrowGreen; onClicked: page.addSeat(true) }
                Item { visible: !page.narrow; Layout.fillWidth: true }
                Text { visible: page.lan; text: qsTr("Port:"); color: Theme.surfaceText; font.pixelSize: 15 }
                FinansSpinBox { id: port; visible: page.lan; from: 1024; to: 65535; value: 45454; editable: true }
            }

            RowLayout {
                FinansButton { text: qsTr("Back"); tint: Theme.buttonNeutral; onClicked: page.StackView.view.pop() }
                Item { Layout.fillWidth: true }
                FinansButton {
                    text: page.lan ? qsTr("Open table") : qsTr("Start game")
                    onClicked: {
                        const list = []
                        for (let i = 0; i < seats.count; ++i) {
                            const s = seats.get(i)
                            list.push({ name: s.name, marker: s.marker, ai: s.ai, level: s.level })
                        }
                        GameController.startLocalGame(list, page.lan, port.value)
                        if (page.lan)
                            page.StackView.view.push(Qt.resolvedUrl("LobbyPage.qml"))
                    }
                }
            }
        }
    }
}
