// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Item {
    id: page
    property bool lan: false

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

    DialogBackground {
        anchors.centerIn: parent
        opaque: true // on the see-through menu window
        CardShadow {}
        width: Math.min(parent.width - 40, 720)
        height: Math.min(parent.height - 40, 640)

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.dialogPadding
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
                    }
                    TextField {
                        Layout.fillWidth: true
                        text: seatRow.name
                        onTextEdited: seats.setProperty(seatRow.index, "name", text)
                    }
                    ComboBox {
                        id: markerBox
                        Layout.preferredWidth: 170
                        model: GameController.markers
                        textRole: "label"
                        valueRole: "id"
                        // indexOfValue() is not bound to the model: look again once it has entries.
                        currentIndex: count > 0 ? indexOfValue(seatRow.marker) : -1
                        onActivated: page.pickMarker(seatRow.index, currentValue)
                        // Pieces other players have are greyed out.
                        delegate: ItemDelegate {
                            required property var modelData
                            required property int index
                            width: ListView.view ? ListView.view.width : implicitWidth
                            text: modelData.label
                            highlighted: markerBox.highlightedIndex === index
                            enabled: {
                                const at = page.usedMarkers.indexOf(modelData.id)
                                return at < 0 || at === seatRow.index
                            }
                            // The style draws a disabled entry like any other.
                            contentItem: Text {
                                text: parent.text
                                font: parent.font
                                elide: Text.ElideRight
                                verticalAlignment: Text.AlignVCenter
                                color: !parent.enabled ? Theme.surfaceTextDim
                                     : parent.highlighted ? parent.palette.highlightedText : parent.palette.text
                            }
                        }
                    }
                    ComboBox {
                        Layout.preferredWidth: 130
                        model: [qsTr("Human"), qsTr("Computer")]
                        currentIndex: seatRow.ai ? 1 : 0
                        onActivated: seats.setProperty(seatRow.index, "ai", currentIndex === 1)
                    }
                    // How well the computer plays; kept while switching to human and back.
                    ComboBox {
                        Layout.preferredWidth: 110
                        opacity: seatRow.ai ? 1 : 0
                        enabled: seatRow.ai
                        model: GameController.aiLevels
                        textRole: "label"
                        valueRole: "id"
                        currentIndex: count > 0 ? indexOfValue(seatRow.level) : -1
                        onActivated: seats.setProperty(seatRow.index, "level", currentValue)
                    }
                    ToolButton {
                        text: "✕"
                        enabled: seats.count > 1
                        onClicked: seats.remove(seatRow.index)
                    }
                }
            }

            RowLayout {
                spacing: 8
                FinansButton { text: qsTr("Add player"); enabled: seats.count < 6; onClicked: page.addSeat(false) }
                FinansButton { text: qsTr("Add computer"); enabled: seats.count < 6; tint: Theme.arrowGreen; onClicked: page.addSeat(true) }
                Item { Layout.fillWidth: true }
                Text { visible: page.lan; text: qsTr("Port:"); color: Theme.surfaceText }
                SpinBox { id: port; visible: page.lan; from: 1024; to: 65535; value: 45454; editable: true }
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
