// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Where a player's piece is and how it walks, without drawing it: walks
// square by square along the path sent by the server with a little hop per
// step, and faces the direction of travel. BoardView has one per player;
// the board that is shown draws the pieces where these are (Piece2D on the
// flat board, Board3D's models on the 3D one). Its x and y are board units.
Item {
    id: walker
    required property int playerId
    property string markerId
    property bool active: false
    property bool bankrupt: false
    property int stepDuration: 230
    // While true, a walk waits (queued) until it turns false: the dice are
    // still rolling.
    property bool held: false
    readonly property bool moving: stepAnim.running || queue.length > 0
    // Steps of the walk still to finish, the one under way included.
    readonly property int stepsLeft: queue.length + (stepAnim.running ? 1 : 0)
    readonly property real centerX: x + width / 2
    readonly property real centerY: y + height / 2
    readonly property string kind: markerId.split("_")[0]
    // Which way the piece faces, in degrees on the board: 0 right, 90 down.
    property real heading: 180
    property var queue: []
    // How high the piece is in its hop, 0 to 1.
    property real hop: 0
    // A walk without hops, at an even speed from start to end: it speeds up
    // on the first square and slows down on the last only. For riding in
    // the piece (the "driver" camera mode).
    property bool smoothWalk: false

    signal walkFinished()
    // The first step of a walk has begun: the piece leaves its square.
    signal departed()
    property bool onTheWay: false

    // A piece's footprint: about 50 long and 28 deep.
    width: 50
    height: 28
    visible: false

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
        const first = !onTheWay
        if (!onTheWay) {
            onTheWay = true
            departed()
        }
        const q = queue.slice()
        const pt = q.shift()
        queue = q
        const last = q.length === 0
        const tx = pt.x - width / 2
        const ty = pt.y - height / 2
        if (Math.hypot(tx - x, ty - y) > 1)
            heading = Math.atan2(ty - y, tx - x) * 180 / Math.PI
        const dist = Math.hypot(tx - x, ty - y)
        let d, easing
        if (smoothWalk) {
            // At a square's length per stepDuration; a step that speeds up
            // or slows down takes twice as long, to meet that speed.
            const linear = !first && !last
            d = Math.max(60, Math.min(2000, stepDuration * dist / 90 * (linear ? 1 : 2)))
            easing = first && last ? Easing.InOutQuad : first ? Easing.InQuad
                   : last ? Easing.OutQuad : Easing.Linear
        } else {
            // One square at a time, at a steady pace, like a hand moving the
            // piece.
            d = stepDuration * Math.max(1, Math.min(4, dist / 90))
            easing = Easing.InOutQuad
        }
        animX.to = tx
        animY.to = ty
        animX.duration = d
        animY.duration = d
        animX.easing.type = easing
        animY.easing.type = easing
        hopUp.to = smoothWalk ? 0 : 1
        hopUp.duration = d / 2
        hopDown.duration = d / 2
        stepAnim.start()
    }

    ParallelAnimation {
        id: slideAnim
        NumberAnimation { id: slideX; target: walker; property: "x"; duration: 300; easing.type: Easing.InOutQuad }
        NumberAnimation { id: slideY; target: walker; property: "y"; duration: 300; easing.type: Easing.InOutQuad }
    }

    ParallelAnimation {
        id: stepAnim
        NumberAnimation { id: animX; target: walker; property: "x"; easing.type: Easing.InOutQuad }
        NumberAnimation { id: animY; target: walker; property: "y"; easing.type: Easing.InOutQuad }
        SequentialAnimation {
            NumberAnimation { id: hopUp; target: walker; property: "hop"; to: 1; easing.type: Easing.OutQuad }
            NumberAnimation { id: hopDown; target: walker; property: "hop"; to: 0; easing.type: Easing.InQuad }
        }
        onFinished: walker.nextStep()
    }
}
