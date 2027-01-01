// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import Finans

// In the driver's seat (BoardView's "driver" mode), a slim card at the top
// of the view about the square the vehicle has stopped on: what counts on
// landing, its price or its owner and the rent that applies (less what the
// driver's shares in it take off; SquareFacts without the details). A click
// on it shows all the square's details (detailsRequested). It goes when the vehicle drives on or the card is closed. In the dialog style (see "Dialogs" in docs/DEVELOPMENT.md).
Item {
    id: info
    property Item rider: null
    // Where the card's top is.
    property real cardTop: 16

    readonly property bool driving: rider !== null && rider.moving
    // The square the card is about: where the vehicle stands.
    readonly property int standing: rider && !rider.moving
                                    ? (rider.shownSquare > 0 ? rider.shownSquare : rider.modelPosition) : 0
    // The square of the card: where the vehicle has stood a moment, so that
    // no card flashes up when a square sends it on.
    property int stoodOn: 0
    onStandingChanged: { stoodOn = 0; if (standing > 0) stand.restart() }
    Timer { id: stand; interval: 500; onTriggered: info.stoodOn = info.standing }
    property int closedOn: 0 // the card closed on this square
    // The card was clicked: show the square's details.
    signal detailsRequested(int square)
    onDrivingChanged: if (driving) closedOn = 0
    onRiderChanged: closedOn = 0

    function ownerOf(n) {
        const o = GameController.owners[n]
        return o !== undefined ? GameController.players[o] : undefined
    }
    function colorOf(p) {
        return p && p.marker ? GameController.markerColor(p.marker) : Theme.surfaceBorder
    }

    // Presses on the card stay there: they would turn the driver's
    // head (BoardView's look handler).
    component Frame: DialogBackground {
        id: frame
        signal clicked()
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            preventStealing: true
            cursorShape: Qt.PointingHandCursor
            onClicked: (mouse) => { if (mouse.button === Qt.LeftButton) frame.clicked() }
            onWheel: (wheel) => wheel.accepted = true
        }
    }

    Frame {
        id: card
        // The square shown: the last one stood on, kept while the card fades.
        property int n: 0
        readonly property bool shown: info.stoodOn > 0 && info.closedOn !== info.stoodOn
        onShownChanged: if (shown) n = info.stoodOn
        Connections {
            target: info
            function onStoodOnChanged() { if (card.shown) card.n = info.stoodOn }
        }
        readonly property var sq: n > 0 ? GameController.square(n) : ({})
        readonly property var owner: n > 0 ? info.ownerOf(n) : undefined
        accent: Theme.surfaceBorder
        anchors.horizontalCenter: parent.horizontalCenter
        y: info.cardTop
        width: Math.min(360, info.width - 32)
        height: cardColumn.implicitHeight + 2 * 11
        onClicked: info.detailsRequested(n)
        opacity: shown ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 250 } }

        ColumnLayout {
            id: cardColumn
            x: 16
            y: 9
            width: parent.width - 32
            spacing: 2

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                // Some squares are named by what they do, a whole sentence:
                // it wraps rather than being cut short.
                Text {
                    Layout.fillWidth: true
                    // A blank square (50) has no name.
                    text: card.n > 0 ? card.sq.name || qsTr("Empty square") : ""
                    color: Theme.surfaceText
                    font.pixelSize: 16
                    font.bold: true
                    wrapMode: Text.WordWrap
                }
                Text {
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 2
                    text: qsTr("Square %1").arg(card.n)
                    color: Theme.surfaceTextDim
                    font.pixelSize: 12
                }
                // Close until the vehicle drives on.
                Text {
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 0
                    text: Theme.cross
                    color: closeArea.containsMouse ? Theme.surfaceText : Theme.surfaceTextDim
                    font.pixelSize: 15
                    MouseArea {
                        id: closeArea
                        anchors.fill: parent
                        anchors.margins: -8
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: info.closedOn = card.n
                    }
                }
            }
            // A rule in the owner's colour.
            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 3
                Layout.bottomMargin: 4
                implicitHeight: 2
                color: card.owner !== undefined ? info.colorOf(card.owner) : Theme.surfaceBorder
            }
            SquareFacts {
                Layout.fillWidth: true
                number: card.n
                viewer: info.rider ? info.rider.playerId : -1
                detailed: false
            }
        }
    }
}
