// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// The big yellow arrow of the move squares, filling the box and pointing
// up, down, left or right.
Shape {
    id: arrow
    property string direction: "up"
    property color color: Theme.stripYellow
    // The shaft, in the arrow's own box, where text fits.
    readonly property bool vertical: direction === "up" || direction === "down"
    readonly property real along: vertical ? height : width
    readonly property real across: vertical ? width : height
    readonly property real head: Math.min(along * 0.42, across * 0.62)
    readonly property real shaft: across * 0.64
    readonly property rect shaftRect: {
        const a0 = direction === "up" || direction === "left" ? head * 0.55 : 0
        const len = along - head * 0.55
        const c0 = (across - shaft) / 2
        return vertical ? Qt.rect(c0, a0, shaft, len) : Qt.rect(a0, c0, len, shaft)
    }

    ShapePath {
        fillColor: arrow.color
        strokeColor: Theme.ink
        strokeWidth: 1
        joinStyle: ShapePath.MiterJoin
        PathPolyline {
            path: {
                const L = arrow.along, A = arrow.across, hd = arrow.head
                const s0 = (A - arrow.shaft) / 2, s1 = (A + arrow.shaft) / 2
                // Pointing towards u = 0, in (u along, v across).
                const uv = [[0, A / 2], [hd, 0], [hd, s0], [L, s0], [L, s1], [hd, s1], [hd, A], [0, A / 2]]
                return uv.map(p => {
                    switch (arrow.direction) {
                    case "up": return Qt.point(p[1], p[0])
                    case "down": return Qt.point(p[1], L - p[0])
                    case "left": return Qt.point(p[0], p[1])
                    default: return Qt.point(L - p[0], p[1])
                    }
                })
            }
        }
    }
}
