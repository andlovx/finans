// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// In the driver's seat (BoardView's "driver" mode), a strip at the top of
// the view with the road ahead, as a navigator shows it: the square the
// vehicle is on and the next ones, each in its colour with its number and
// a band in its owner's colour. While it walks, the squares still to pass
// are outlined, the one it stops on is marked, and the steps left count
// down. A click on a square, or on "You are here" for the one it is on,
// shows its details, as a click on the board does (BoardView.showDetails). In the dialog style (see "Dialogs" in
// docs/DEVELOPMENT.md).
DialogBackground {
    id: strip
    // A square, or "You are here", was clicked.
    signal squareClicked(int square)
    property Item rider: null
    // The squares still to walk over, the last where it stops
    // (BoardView.routeAhead), while the rider walks.
    property var route: []
    readonly property bool walking: rider !== null && rider.moving && route.length > 0
    readonly property int squareCount: GameController.squares.length

    // The square it is on: where it stands, or on the way the one it last
    // passed.
    readonly property int here: {
        if (!rider)
            return 0
        if (walking) {
            const next = route[0]
            return next > 1 ? next - 1 : squareCount
        }
        return rider.shownSquare > 0 ? rider.shownSquare : rider.modelPosition
    }
    // The squares shown: where it is and the next ones along the track.
    readonly property int ahead: 8
    readonly property var squares: {
        const out = []
        if (here <= 0 || squareCount === 0)
            return out
        for (let i = 0; i <= ahead; ++i)
            out.push((here - 1 + i) % squareCount + 1)
        return out
    }
    // A square pointed at elsewhere (BoardView.pointedSquare): marked like
    // the one it stops on.
    property int pointed: 0
    // Where it stops, while walking, if the strip shows it.
    readonly property int stop: walking ? route[route.length - 1] : 0

    width: row.implicitWidth + 24
    height: row.implicitHeight + 16
    opacity: here > 0 ? 1 : 0
    visible: opacity > 0

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 5

        // Steps left while walking; else "You are here", which shows the
        // square's details.
        ColumnLayout {
            id: hereColumn
            Layout.preferredWidth: 64
            spacing: 0
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: strip.walking ? strip.route.length : "●"
                color: strip.walking ? "#ffd23f" : hereArea.containsMouse ? Theme.surfaceText : Theme.surfaceTextDim
                font.pixelSize: strip.walking ? 26 : 12
                font.bold: true
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: strip.walking ? (strip.route.length === 1 ? qsTr("step to go") : qsTr("steps to go")) : qsTr("You are here")
                color: !strip.walking && hereArea.containsMouse ? Theme.surfaceText : Theme.surfaceTextDim
                font.pixelSize: 11
            }
        }

        Repeater {
            model: strip.squares
            Rectangle {
                id: tile
                required property int modelData
                required property int index
                readonly property var sq: GameController.square(modelData)
                readonly property var ownerId: GameController.owners[modelData]
                readonly property var owner: ownerId !== undefined ? GameController.players[ownerId] : undefined
                readonly property bool current: index === 0
                readonly property bool onRoute: strip.walking && strip.route.indexOf(modelData) >= 0
                readonly property bool isStop: modelData === strip.stop || modelData === strip.pointed
                implicitWidth: current ? 58 : 46
                implicitHeight: current ? 58 : 46
                Layout.alignment: Qt.AlignVCenter
                radius: 5
                color: sq.movesOn ? Theme.arrowGreen : Theme.squareColor(sq.type, sq.kind)
                border.width: isStop ? 4 : onRoute || current ? 2.5 : 1
                border.color: isStop ? "#ffd23f" : onRoute || current ? "white" : Theme.ink
                opacity: strip.walking && !onRoute && !current ? 0.55 : 1

                Text {
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: tile.owner ? -4 : 0
                    text: tile.modelData
                    color: Theme.ink
                    font.family: Theme.printFont
                    font.pixelSize: tile.current ? 24 : 18
                    font.bold: true
                }
                // The owner's colour, and a cross when mortgaged.
                Rectangle {
                    visible: tile.owner !== undefined
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: tile.border.width
                    height: tile.current ? 12 : 10
                    radius: 2
                    color: tile.owner ? tile.owner.color : "transparent"
                    Text {
                        anchors.centerIn: parent
                        visible: GameController.mortgages[tile.modelData] !== undefined
                        text: Theme.cross
                        color: "white"
                        font.pixelSize: parent.height
                        font.bold: true
                    }
                }
                // The square's name on hover; a click shows its details.
                // Presses stay here: they would turn the driver's head.
                HoverHandler { id: tileHover }
                MouseArea {
                    anchors.fill: parent
                    preventStealing: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: strip.squareClicked(tile.modelData)
                }
                ToolTip.visible: tileHover.hovered
                ToolTip.text: tile.sq.name || qsTr("Empty square")
            }
        }
    }

    // A click on "You are here" (not while walking). Presses stay here: they
    // would turn the driver's head (BoardView's look handler).
    MouseArea {
        id: hereArea
        x: row.x + hereColumn.x - 6
        width: hereColumn.width + 12
        height: strip.height
        enabled: !strip.walking
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.PointingHandCursor
        onClicked: strip.squareClicked(strip.here)
    }
}
