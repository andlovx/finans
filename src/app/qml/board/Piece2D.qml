// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A player's piece on the flat board (Board2D), drawn where its walker
// (PieceWalker) is: in 3D (Marker3D), each piece a 3D view of its own, or as
// pictures of its 3D model without a 3D graphics API (the software
// renderer) or when the "3D pieces" setting is off.
Item {
    id: marker
    required property Item walker
    readonly property string markerId: walker.markerId
    readonly property string kind: walker.kind
    readonly property real hop: walker.hop
    readonly property real heading: walker.heading
    // Pictures instead of 3D when asked for (the "3D pieces" setting).
    property bool pictures: false
    readonly property bool in3D: !pictures && ["car", "train", "boat", "plane"].includes(kind)
                                 && GraphicsInfo.api !== GraphicsInfo.Software
    // How far the board leans back, in degrees (as it animates).
    property real tiltAngle: 0
    // Polished 3D pieces (the "Glossy pieces" setting).
    property bool glossy: false
    // How much the board is zoomed: a 3D piece renders that much finer, so
    // that it stays sharp when the board scales it up.
    property real detail: 1
    // Undoes the tilted board's perspective at the piece (Board2D.upright()).
    property matrix4x4 upright: Qt.matrix4x4()
    // The piece's base stands in the middle of the marker, on its square's
    // anchor. A view from above at `elevation` degrees is centred 20 units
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
    opacity: walker.bankrupt ? 0.3 : 1

    // Shadow on the board; shrinks as the piece lifts. A 3D piece casts its
    // own.
    Rectangle {
        visible: !marker.in3D
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.78 - 5
        width: parent.width * (0.85 - marker.hop * 0.2)
        height: parent.height * 0.25
        radius: height / 2
        color: "#000000"
        opacity: 0.35 - marker.hop * 0.15
    }

    // Pulsing ring for the player whose turn it is.
    Rectangle {
        anchors.centerIn: parent
        width: parent.width * 1.35
        height: width
        radius: width / 2
        color: "transparent"
        border.width: 3
        border.color: GameController.markerColor(marker.markerId)
        visible: marker.walker.active
        SequentialAnimation on opacity {
            running: marker.walker.active
            loops: Animation.Infinite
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

        // Made only where it is used: each one is a 3D view of its own.
        Loader {
            active: marker.in3D
            anchors.centerIn: parent
            // The base on the anchor. The hop happens inside the 3D view, so the
            // shadow stays on the board.
            anchors.verticalCenterOffset: -marker.baseBelowCentre(90 - marker.tiltAngle)
            sourceComponent: Marker3D {
                readonly property real detail: Math.max(1, Math.min(4, marker.detail))
                // Room for the piece turned any way, and for its shadow; the
                // boat and the plane are larger than the others.
                width: (marker.large ? 120 : 84) * detail
                height: (marker.large ? 100 : 72) * detail
                magnification: 0.5 * detail
                scale: 1 / detail
                lift: marker.hop
                glossy: marker.glossy
                kind: marker.kind
                color: GameController.markerColor(marker.markerId)
                heading: marker.heading
                // Seen as the board is: from straight above when it lies flat,
                // from 52 degrees above when it leans back 38.
                elevation: 90 - marker.tiltAngle
            }
        }

        // Where the board cannot draw in 3D: pictures of the 3D piece, framed
        // like the 3D view above. On the flat board (or nearly), seen from
        // straight above and turned to where it is going; on the tilted board,
        // seen from 52 degrees above, turned the nearest way.
        Image {
            visible: !marker.in3D && marker.seenFromAbove
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -marker.hop * 11
            width: marker.large ? 120 : 84
            height: width
            source: visible ? GameController.markerTopSource(marker.markerId) : ""
            sourceSize: Qt.size(width * 2, height * 2)
            smooth: true
            mipmap: true
            rotation: marker.heading
            Behavior on rotation { RotationAnimation { duration: 260; direction: RotationAnimation.Shortest } }
        }
        Image {
            visible: !marker.in3D && !marker.seenFromAbove
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -marker.baseBelowCentre(52) - marker.hop * 11
            width: marker.large ? 120 : 84
            height: marker.large ? 100 : 72
            source: visible ? GameController.markerViewSource(marker.markerId, marker.heading) : ""
            sourceSize: Qt.size(width * 2, height * 2)
            smooth: true
            mipmap: true
        }
    }
}
