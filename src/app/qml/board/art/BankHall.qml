// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// The picture inside the bank's horseshoe: BANK over the arch, and the
// banking hall behind it in perspective, with a tiled floor, a pillar, the
// counter with its cashiers and a few customers. Drawn upright, for a player
// sitting at the right edge of the board; the board turns it, as on the
// original. Our own drawing in the style of the board.
Item {
    id: hall
    clip: true
    readonly property real w: width
    readonly property real h: height
    // The arch's dark band with BANK, then the hall below it.
    readonly property real hallTop: h * 0.3
    // The back wall, and where the lines of the room meet.
    readonly property rect back: Qt.rect(w * 0.38, h * 0.43, w * 0.36, h * 0.21)
    readonly property real s: back.width / w
    readonly property point vp: Qt.point(back.x / (1 - s), (back.y - s * hallTop) / (1 - s))
    readonly property real floorFront: vp.y + (back.y + back.height - vp.y) / s

    // A point on the line from the vanishing point through p, at height y.
    function along(p, y) {
        const t = (y - vp.y) / (p.y - vp.y)
        return Qt.point(vp.x + (p.x - vp.x) * t, y)
    }

    component Fill: ShapePath {
        id: fillPath
        property var points: []
        strokeColor: "transparent"
        PathPolyline { path: fillPath.points.length ? fillPath.points.concat([fillPath.points[0]]) : [] }
    }
    component Lines: ShapePath {
        id: linePath
        property var segments: [] // [[p, q], ...]
        fillColor: "transparent"
        strokeWidth: Math.max(0.5, hall.h * 0.004)
        PathMultiline { paths: linePath.segments }
    }

    Rectangle { anchors.fill: parent; color: Theme.boardBase }

    Shape {
        id: room
        anchors.fill: parent
        readonly property real b: hall.back.y + hall.back.height
        readonly property real bx0: hall.back.x
        readonly property real bx1: hall.back.x + hall.back.width
        // Ceiling, walls and floor
        Fill {
            fillColor: "#eef2f6"
            points: [Qt.point(0, hall.hallTop), Qt.point(hall.w, hall.hallTop), Qt.point(room.bx1, hall.back.y), Qt.point(room.bx0, hall.back.y)]
        }
        Fill {
            fillColor: "#b7cbe0"
            points: [Qt.point(0, hall.hallTop), Qt.point(room.bx0, hall.back.y), Qt.point(room.bx0, room.b), Qt.point(0, hall.floorFront)]
        }
        Fill {
            fillColor: "#a9c0d9"
            points: [Qt.point(hall.w, hall.hallTop), Qt.point(room.bx1, hall.back.y), Qt.point(room.bx1, room.b), Qt.point(hall.w, hall.floorFront)]
        }
        Fill {
            fillColor: "#c8d8e9"
            points: [Qt.point(room.bx0, hall.back.y), Qt.point(room.bx1, hall.back.y), Qt.point(room.bx1, room.b), Qt.point(room.bx0, room.b)]
        }
        Fill {
            fillColor: "#e8eef5"
            points: [Qt.point(room.bx0, room.b), Qt.point(room.bx1, room.b), Qt.point(hall.w, hall.floorFront), Qt.point(hall.w, hall.h),
                     Qt.point(0, hall.h), Qt.point(0, hall.floorFront)]
        }
        // Window in the left wall, door in the back wall
        Fill {
            fillColor: "#eef6fb"
            points: {
                const p = (x, y) => Qt.point(x, y)
                const a = hall.along(p(room.bx0, hall.back.y + hall.back.height * 0.12), hall.hallTop + (hall.back.y - hall.hallTop) * 0.55 + hall.h * 0.04)
                return [p(hall.w * 0.08, hall.hallTop + hall.h * 0.1), p(hall.w * 0.27, hall.back.y - hall.h * 0.0 + hall.h * 0.02),
                        p(hall.w * 0.27, room.b - hall.h * 0.06), p(hall.w * 0.08, hall.floorFront - hall.h * 0.2)]
            }
        }
        Lines {
            strokeColor: "#7e9ab8"
            segments: {
                const p = (x, y) => Qt.point(x, y)
                const x0 = hall.w * 0.08, x1 = hall.w * 0.27
                const t0 = hall.hallTop + hall.h * 0.1, t1 = hall.back.y + hall.h * 0.02
                const b0 = hall.floorFront - hall.h * 0.2, b1 = room.b - hall.h * 0.06
                const xm = (x0 + x1) / 2, tm = (t0 + t1) / 2, bm = (b0 + b1) / 2
                return [[p(xm, tm), p(xm, bm)], [p(x0, (t0 + b0) / 2), p(x1, (t1 + b1) / 2)],
                        [p(x0, t0), p(x1, t1), p(x1, b1), p(x0, b0), p(x0, t0)]]
            }
        }
        Fill {
            fillColor: "#8ea9c6"
            points: [Qt.point(hall.w * 0.62, hall.back.y + hall.back.height * 0.25), Qt.point(hall.w * 0.7, hall.back.y + hall.back.height * 0.25),
                     Qt.point(hall.w * 0.7, room.b), Qt.point(hall.w * 0.62, room.b)]
        }
        // Ceiling panels and floor tiles, in perspective
        Lines {
            strokeColor: "#c3cfdb"
            segments: {
                const out = []
                const n = 10
                for (let i = 0; i <= n; ++i) {
                    const xb = room.bx0 + (room.bx1 - room.bx0) * i / n
                    out.push([Qt.point(xb, hall.back.y), hall.along(Qt.point(xb, hall.back.y), hall.hallTop)])
                }
                for (const t of [0.25, 0.5, 0.72]) {
                    const y = hall.hallTop + (hall.back.y - hall.hallTop) * t
                    out.push([hall.along(Qt.point(room.bx0, hall.back.y), y), hall.along(Qt.point(room.bx1, hall.back.y), y)])
                }
                return out
            }
        }
        Lines {
            strokeColor: "#5b86bf"
            segments: {
                const out = []
                const n = 12
                for (let i = -6; i <= n + 6; ++i) {
                    const xb = room.bx0 + (room.bx1 - room.bx0) * i / n
                    out.push([Qt.point(xb, room.b), hall.along(Qt.point(xb, room.b), hall.h)])
                }
                for (const t of [0.06, 0.14, 0.25, 0.4, 0.6, 0.85]) {
                    const y = room.b + (hall.h - room.b) * t
                    out.push([Qt.point(0, y), Qt.point(hall.w, y)])
                }
                return out
            }
        }
    }

    // Behind the counter: two cashiers
    Figure {
        x: hall.w * 0.66 - width / 2
        y: hall.back.y + hall.back.height * 0.95 - height
        height: hall.h * 0.2
        coat: "#33405a"
        hair: "#2a201a"
    }
    Figure {
        x: hall.w * 0.84 - width / 2
        y: hall.h * 0.74 - height
        height: hall.h * 0.33
        coat: "#2d3442"
        hair: "#d8c8b0"
    }

    // The counter: from the back wall out towards the front right
    Shape {
        anchors.fill: parent
        Fill {
            fillColor: "#a8612b"
            points: [Qt.point(hall.w * 0.55, hall.h * 0.6), Qt.point(hall.w * 1.02, hall.h * 0.73),
                     Qt.point(hall.w * 1.02, hall.h * 0.97), Qt.point(hall.w * 0.55, hall.h * 0.67)]
        }
        Fill {
            fillColor: "#e3c18a"
            points: [Qt.point(hall.w * 0.56, hall.h * 0.58), Qt.point(hall.w * 1.02, hall.h * 0.69),
                     Qt.point(hall.w * 1.02, hall.h * 0.73), Qt.point(hall.w * 0.55, hall.h * 0.6)]
        }
        Lines {
            strokeColor: Theme.ink
            segments: [[Qt.point(hall.w * 0.55, hall.h * 0.6), Qt.point(hall.w * 1.02, hall.h * 0.73)],
                       [Qt.point(hall.w * 0.55, hall.h * 0.6), Qt.point(hall.w * 0.55, hall.h * 0.67)],
                       [Qt.point(hall.w * 0.55, hall.h * 0.635), Qt.point(hall.w * 1.02, hall.h * 0.85)]]
        }
    }
    // KASSA sign on the counter
    Rectangle {
        x: hall.w * 0.83
        y: hall.h * 0.64
        width: hall.w * 0.1
        height: hall.h * 0.045
        rotation: 14
        color: "#f4f1e8"
        border.color: Theme.ink
        border.width: Math.max(0.5, hall.h * 0.004)
        Text {
            anchors.centerIn: parent
            text: "KASSA"
            font.family: Theme.printFont
            font.bold: true
            font.pixelSize: parent.height * 0.7
            color: Theme.ink
        }
    }

    // The pillar
    Rectangle {
        x: hall.w * 0.36
        y: hall.hallTop + (hall.back.y - hall.hallTop) * 0.3
        width: hall.w * 0.045
        height: hall.h * 0.92 - y
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "#ffffff" }
            GradientStop { position: 0.6; color: "#dde4ec" }
            GradientStop { position: 1; color: "#aab6c4" }
        }
        border.color: Theme.ink
        border.width: Math.max(0.5, hall.h * 0.004)
    }

    // Customers: one at the counter, a couple walking in
    Figure {
        x: hall.w * 0.62 - width / 2
        y: hall.h * 0.95 - height
        height: hall.h * 0.42
        coat: "#dcb878"
        legs: "#3c4f7c"
        longCoat: true
    }
    Figure {
        x: hall.w * 0.15 - width / 2
        y: hall.h * 0.97 - height
        height: hall.h * 0.42
        coat: "#c0443a"
        hair: "#7a3a20"
        skirt: true
        step: 0.5
    }
    Figure {
        x: hall.w * 0.25 - width / 2
        y: hall.h * 0.985 - height
        height: hall.h * 0.46
        coat: "#3f5f9c"
        legs: "#d9c79a"
        hat: true
        step: -0.5
    }

    // BANK over the arch
    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        y: hall.hallTop * 0.12
        height: hall.hallTop * 0.84
        verticalAlignment: Text.AlignVCenter
        text: "BANK"
        font.family: Theme.printFont
        font.bold: true
        font.pixelSize: hall.hallTop * 0.8
        font.letterSpacing: hall.hallTop * 0.06
        color: "#f3ecd9"
    }
}
