// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A player's piece. Walks square by square along the path sent by the server
// with a little hop per step, and faces the direction of travel.
Item {
    id: marker
    required property int playerId
    property string markerId
    property bool active: false
    property bool bankrupt: false
    property int stepDuration: 230
    // While true, a walk waits (queued) until it turns false: the dice are
    // still rolling.
    property bool held: false
    readonly property bool moving: stepAnim.running || queue.length > 0
    readonly property real centerX: x + width / 2
    readonly property real centerY: y + height / 2
    // The pieces are drawn in 3D (Marker3D), or as pictures of their 3D
    // models without a 3D graphics API (the software renderer).
    readonly property string kind: markerId.split("_")[0]
    // Pictures instead of 3D when asked for (the "3D pieces" setting).
    property bool pictures: false
    readonly property bool in3D: !pictures && ["car", "train", "boat", "plane"].includes(kind)
                                 && GraphicsInfo.api !== GraphicsInfo.Software
    // Which way the piece faces, in degrees on the board: 0 right, 90 down.
    property real heading: 180
    // How far the board leans back, in degrees (as it animates). A 3D piece
    // is stretched to make up for it, so that it is not seen squashed.
    property real tiltAngle: 0
    // Polished 3D pieces (the "Glossy pieces" setting).
    property bool glossy: false
    // How much the board is zoomed: a 3D piece renders that much finer, so
    // that it stays sharp when the board scales it up.
    property real detail: 1
    property var queue: []
    property real hop: 0
    // The piece's base stands in the middle of the marker, on its square's
    // anchor. A view from above at `elevation` degrees is centred 20 units
    // above the base, at half a pixel a unit: so far below the middle of the
    // view the base is drawn.
    function baseBelowCentre(elevation) {
        return 20 * Math.cos(elevation * Math.PI / 180) * 0.5
    }

    signal walkFinished()
    // The first step of a walk has begun: the piece leaves its square.
    signal departed()
    property bool onTheWay: false

    width: 50
    height: 28
    z: active ? 10 : 5
    opacity: bankrupt ? 0.3 : 1

    function place(pt) {
        stepAnim.stop()
        slideAnim.stop()
        queue = []
        onTheWay = false
        x = pt.x - width / 2
        y = pt.y - height / 2
    }

    // Slides to a nearby spot on the same square, to make room for a piece
    // that arrives or to close up after one that leaves.
    function slideTo(pt) {
        if (moving)
            return
        const tx = pt.x - width / 2
        const ty = pt.y - height / 2
        if (Math.hypot(tx - x, ty - y) < 0.5)
            return
        slideAnim.stop()
        slideX.to = tx
        slideY.to = ty
        slideAnim.start()
    }

    function walk(points) {
        slideAnim.stop()
        queue = queue.concat(points)
        if (!stepAnim.running && !held)
            nextStep()
    }

    onHeldChanged: if (!held && !stepAnim.running && queue.length > 0) nextStep()

    function nextStep() {
        // A walk that has ended ends, even when the next dice are rolling.
        if (queue.length === 0) {
            onTheWay = false
            walkFinished()
            return
        }
        if (held)
            return
        if (!onTheWay) {
            onTheWay = true
            departed()
        }
        const q = queue.slice()
        const pt = q.shift()
        queue = q
        const tx = pt.x - width / 2
        const ty = pt.y - height / 2
        if (Math.hypot(tx - x, ty - y) > 1)
            heading = Math.atan2(ty - y, tx - x) * 180 / Math.PI
        const dist = Math.hypot(tx - x, ty - y)
        // One square at a time, at a steady pace, like a hand moving the piece.
        const d = stepDuration * Math.max(1, Math.min(4, dist / 90))
        animX.to = tx
        animY.to = ty
        animX.duration = d
        animY.duration = d
        hopUp.duration = d / 2
        hopDown.duration = d / 2
        stepAnim.start()
    }

    ParallelAnimation {
        id: slideAnim
        NumberAnimation { id: slideX; target: marker; property: "x"; duration: 300; easing.type: Easing.InOutQuad }
        NumberAnimation { id: slideY; target: marker; property: "y"; duration: 300; easing.type: Easing.InOutQuad }
    }

    ParallelAnimation {
        id: stepAnim
        NumberAnimation { id: animX; target: marker; property: "x"; easing.type: Easing.InOutQuad }
        NumberAnimation { id: animY; target: marker; property: "y"; easing.type: Easing.InOutQuad }
        SequentialAnimation {
            NumberAnimation { id: hopUp; target: marker; property: "hop"; to: 1; easing.type: Easing.OutQuad }
            NumberAnimation { id: hopDown; target: marker; property: "hop"; to: 0; easing.type: Easing.InQuad }
        }
        onFinished: marker.nextStep()
    }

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
        visible: marker.active
        SequentialAnimation on opacity {
            running: marker.active
            loops: Animation.Infinite
            NumberAnimation { from: 0.9; to: 0.2; duration: 700 }
            NumberAnimation { from: 0.2; to: 0.9; duration: 700 }
        }
    }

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
            readonly property bool large: marker.kind === "boat" || marker.kind === "plane"
            width: (large ? 120 : 84) * detail
            height: (large ? 100 : 72) * detail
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
            // The tilted board foreshortens everything on it; stretch the
            // piece back up by as much, about the point where its wheels meet
            // the board (the view is centred 20 units above it). Qt applies
            // the item's scale, about its centre, before this.
            transform: Scale {
                origin.x: width / 2
                origin.y: height / 2 + 20 * Math.cos(elevation * Math.PI / 180) * magnification * scale
                yScale: 1 / Math.cos(marker.tiltAngle * Math.PI / 180)
            }
        }
    }

    // Where the board cannot draw in 3D: pictures of the 3D piece, framed
    // like the 3D view above. On the flat board (or nearly), seen from
    // straight above and turned to where it is going; on the tilted board,
    // seen from 52 degrees above, turned the nearest way and stretched like
    // the 3D piece.
    readonly property bool large: kind === "boat" || kind === "plane"
    readonly property bool seenFromAbove: tiltAngle < 19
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
        // As for the 3D piece: about where the piece meets the board, 20
        // units below the middle at half a pixel a unit, seen from 52 degrees.
        transform: Scale {
            origin.x: width / 2
            origin.y: height / 2 + 20 * Math.cos(52 * Math.PI / 180) * 0.5
            yScale: 1 / Math.cos(marker.tiltAngle * Math.PI / 180)
        }
    }
}
