// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Live thumbnail of the board with the visible area marked. Click to jump.
// From the driver's seat it shows instead where the driver is: their piece
// as an arrow pointing the way it faces (`you`).
Rectangle {
    id: map
    required property Item boardItem
    // The board's part of boardItem, in its own units.
    property rect sourceRect: Qt.rect(0, 0, 1000, 1000)
    property rect viewport: Qt.rect(0, 0, 1000, 1000)
    // Pieces to mark with dots, where boardItem does not show them: a list
    // of { x, y, color } in board units.
    property var pieces: []
    // The visible area's frame; and the piece ridden in, as an arrow:
    // { x, y, heading (degrees, 0 right, 90 down), color }, or null.
    property bool showViewport: true
    property var you: null
    signal jumpTo(real bx, real by)

    width: 180
    height: 180
    color: "#cc1b1b1b"
    radius: 6
    border.color: "#80ffffff"

    ShaderEffectSource {
        id: thumb
        anchors.fill: parent
        anchors.margins: 6
        sourceItem: map.boardItem
        sourceRect: map.sourceRect
        live: map.visible
        smooth: true
    }

    Rectangle {
        visible: map.showViewport
        readonly property real s: thumb.width / 1000
        readonly property real x0: Math.max(0, map.viewport.x)
        readonly property real y0: Math.max(0, map.viewport.y)
        readonly property real x1: Math.min(1000, map.viewport.x + map.viewport.width)
        readonly property real y1: Math.min(1000, map.viewport.y + map.viewport.height)
        x: thumb.x + x0 * s
        y: thumb.y + y0 * s
        width: Math.max(0, x1 - x0) * s
        height: Math.max(0, y1 - y0) * s
        color: "#30ffffff"
        border.color: "white"
        border.width: 2
    }

    Repeater {
        model: map.pieces
        Rectangle {
            required property var modelData
            readonly property real s: thumb.width / 1000
            width: 9
            height: 9
            radius: 4.5
            x: thumb.x + modelData.x * s - width / 2
            y: thumb.y + modelData.y * s - height / 2
            color: modelData.color
            border.color: "white"
            border.width: 1.5
        }
    }

    // The driver: an arrow, in their colour with a white edge, and a ring
    // round it to find it by.
    Item {
        visible: map.you !== null
        readonly property real s: thumb.width / 1000
        x: thumb.x + (map.you ? map.you.x : 0) * s
        y: thumb.y + (map.you ? map.you.y : 0) * s
        Rectangle {
            anchors.centerIn: parent
            width: 30
            height: 30
            radius: 15
            color: "transparent"
            border.color: "white"
            border.width: 1.5
            opacity: 0.8
        }
        Canvas {
            id: arrow
            anchors.centerIn: parent
            width: 22
            height: 22
            rotation: map.you ? map.you.heading : 0
            readonly property color fill: map.you ? map.you.color : "white"
            onFillChanged: requestPaint()
            onPaint: {
                const g = getContext("2d")
                g.reset()
                g.beginPath()
                g.moveTo(21, 11)
                g.lineTo(2, 2)
                g.lineTo(7, 11)
                g.lineTo(2, 20)
                g.closePath()
                g.fillStyle = fill
                g.fill()
                g.lineWidth = 2
                g.strokeStyle = "white"
                g.stroke()
            }
        }
    }

    TapHandler {
        onTapped: (eventPoint) => {
            const p = eventPoint.position
            map.jumpTo((p.x - thumb.x) / thumb.width * 1000, (p.y - thumb.y) / thumb.height * 1000)
        }
    }
}
