// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A player's piece on the flat board (Board2D), drawn where its walker
// (PieceWalker) is, as pictures of its 3D model (MarkerStudio).
Item {
    id: marker
    required property Item walker
    readonly property string markerId: walker.markerId
    readonly property string kind: walker.kind
    readonly property real hop: walker.hop
    readonly property real heading: walker.heading
    // How far the board leans back, in degrees (as it animates).
    property real tiltAngle: 0
    // How much more the piece is turned on the screen than its heading
    // (Board2D.turn).
    property real turn: 0
    // Undoes the tilted board's perspective at the piece (Board2D.upright()).
    property matrix4x4 upright: Qt.matrix4x4()
    // The piece's base stands in the middle of the marker, on its square's
    // anchor. A picture seen from `elevation` degrees is centred 20 units
    // above the base, at half a pixel a unit: so far below the middle of the
    // view the base is drawn.
    function baseBelowCentre(elevation) {
        return 20 * Math.cos(elevation * Math.PI / 180) * 0.5
    }

    x: walker.x
    y: walker.y
    width: walker.width
    height: walker.height
    z: walker.active ? 10 : 5
    // A bankrupt player's piece leaves the board.
    opacity: walker.bankrupt ? 0 : 1
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 600 } }

    // Shadow on the board; shrinks as the piece lifts.
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.78 - 5
        width: parent.width * (0.85 - marker.hop * 0.2)
        height: parent.height * 0.25
        radius: height / 2
        color: "#000000"
        opacity: 0.35 - marker.hop * 0.15
    }

    // The ring for the player whose turn it is: it pulses a few times as
    // the turn comes, then stands still (an endless pulse would have the
    // whole window drawn again every frame).
    Rectangle {
        readonly property bool active: marker.walker.active
        onActiveChanged: if (active) ringPulse.restart()
        Component.onCompleted: if (active) ringPulse.restart()
        opacity: 0.9
        anchors.centerIn: parent
        width: parent.width * 1.35
        height: width
        radius: width / 2
        color: "transparent"
        border.width: 3
        border.color: GameController.markerColor(marker.markerId)
        visible: marker.walker.active
        SequentialAnimation on opacity {
            id: ringPulse
            running: false
            loops: 3
            NumberAnimation { from: 0.9; to: 0.2; duration: 700 }
            NumberAnimation { from: 0.2; to: 0.9; duration: 700 }
        }
    }

    readonly property bool large: kind === "boat" || kind === "plane"
    readonly property bool seenFromAbove: tiltAngle < 19

    // The piece itself, standing on the board: on the tilted board made to
    // stand upright on the screen (`upright`, from Board2D.upright()).
    // The shadow and the ring above lie on the board.
    Item {
        anchors.fill: parent
        transform: Matrix4x4 { matrix: marker.upright }

        // On the flat board (or nearly), seen from straight above and turned
        // to where it is going; on the tilted board, seen from 52 degrees
        // above, turned the nearest way.
        Image {
            visible: marker.seenFromAbove
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -marker.hop * 11
            width: marker.large ? 120 : 84
            height: width
            source: visible ? GameController.markerTopSource(marker.markerId) : ""
            sourceSize: Qt.size(width * 2, height * 2)
            smooth: true
            mipmap: true
            rotation: marker.heading + marker.turn
            Behavior on rotation { RotationAnimation { duration: 260; direction: RotationAnimation.Shortest } }
        }
        Image {
            visible: !marker.seenFromAbove
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -marker.baseBelowCentre(52) - marker.hop * 11
            width: marker.large ? 120 : 84
            height: marker.large ? 100 : 72
            source: visible ? GameController.markerViewSource(marker.markerId, marker.heading + marker.turn) : ""
            sourceSize: Qt.size(width * 2, height * 2)
            smooth: true
            mipmap: true
        }
    }
}
