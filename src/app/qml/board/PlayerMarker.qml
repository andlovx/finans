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
    property bool facingLeft: false
    property var queue: []
    property real hop: 0

    signal walkFinished()

    width: 50
    height: 28
    z: active ? 10 : 5
    opacity: bankrupt ? 0.3 : 1

    function place(pt) {
        stepAnim.stop()
        queue = []
        x = pt.x - width / 2
        y = pt.y - height / 2
    }

    function walk(points) {
        queue = queue.concat(points)
        if (!stepAnim.running && !held)
            nextStep()
    }

    onHeldChanged: if (!held && !stepAnim.running && queue.length > 0) nextStep()

    function nextStep() {
        if (held)
            return
        if (queue.length === 0) {
            walkFinished()
            return
        }
        const q = queue.slice()
        const pt = q.shift()
        queue = q
        const tx = pt.x - width / 2
        const ty = pt.y - height / 2
        if (Math.abs(tx - x) > 1)
            facingLeft = tx < x
        const dist = Math.hypot(tx - x, ty - y)
        // Long walks run faster.
        const speed = queue.length > 8 ? 0.4 : 1
        const d = stepDuration * speed * Math.max(1, Math.min(4, dist / 90))
        animX.to = tx
        animY.to = ty
        animX.duration = d
        animY.duration = d
        hopUp.duration = d / 2
        hopDown.duration = d / 2
        stepAnim.start()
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

    // Shadow on the board; shrinks as the piece lifts.
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.78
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

    Image {
        anchors.fill: parent
        anchors.bottomMargin: marker.hop * marker.height * 0.7
        anchors.topMargin: -marker.hop * marker.height * 0.7
        source: GameController.markerSource(marker.markerId)
        sourceSize: Qt.size(244, 136)
        mirror: !marker.facingLeft
        smooth: true
        mipmap: true
        scale: 1 + marker.hop * 0.15
    }
}
