// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Live thumbnail of the board with the visible area marked. Click to jump.
Rectangle {
    id: map
    required property Item boardItem
    property rect viewport: Qt.rect(0, 0, 1000, 1000)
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
        sourceRect: Qt.rect(0, 0, 1000, 1000)
        live: map.visible
        smooth: true
    }

    Rectangle {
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

    TapHandler {
        onTapped: (eventPoint) => {
            const p = eventPoint.position
            map.jumpTo((p.x - thumb.x) / thumb.width * 1000, (p.y - thumb.y) / thumb.height * 1000)
        }
    }
}
