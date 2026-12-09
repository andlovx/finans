// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// A person in the flat 1950s style of the board's pictures. The item's
// bottom centre is where the feet stand; `height` is the person's height.
Shape {
    id: fig
    property color coat: "#3f5f9c"
    property color legs: "#2b3346"
    property color skin: "#efc8a0"
    property color hair: "#3a2a20"
    property bool hat: false
    property bool longCoat: false // a coat or dress down to the knees
    property bool skirt: false
    property real step: 0 // -1..1: how far the legs are apart, walking
    width: height * 0.42

    readonly property real u: height / 100
    readonly property real cx: width / 2
    readonly property real ink: Math.max(0.5, u * 0.9)

    // Legs
    ShapePath {
        fillColor: fig.skirt ? fig.skin : fig.legs
        strokeColor: Theme.ink
        strokeWidth: fig.ink
        joinStyle: ShapePath.RoundJoin
        PathPolyline {
            readonly property real u: fig.u
            readonly property real s: fig.step * fig.u * 7
            path: [Qt.point(fig.cx - 8 * u, 55 * u), Qt.point(fig.cx - 7 * u - s, 97 * u), Qt.point(fig.cx - 2 * u - s, 97 * u),
                   Qt.point(fig.cx, 62 * u), Qt.point(fig.cx + 2 * u + s, 97 * u), Qt.point(fig.cx + 7 * u + s, 97 * u),
                   Qt.point(fig.cx + 8 * u, 55 * u), Qt.point(fig.cx - 8 * u, 55 * u)]
        }
    }
    // Shoes
    ShapePath {
        fillColor: Theme.ink
        strokeColor: "transparent"
        PathPolyline {
            readonly property real u: fig.u
            readonly property real s: fig.step * fig.u * 7
            path: [Qt.point(fig.cx - 9 * u - s, 96 * u), Qt.point(fig.cx - 1 * u - s, 96 * u), Qt.point(fig.cx - 1 * u - s, 100 * u),
                   Qt.point(fig.cx - 9 * u - s, 100 * u)]
        }
    }
    ShapePath {
        fillColor: Theme.ink
        strokeColor: "transparent"
        PathPolyline {
            readonly property real u: fig.u
            readonly property real s: fig.step * fig.u * 7
            path: [Qt.point(fig.cx + 1 * u + s, 96 * u), Qt.point(fig.cx + 9 * u + s, 96 * u), Qt.point(fig.cx + 9 * u + s, 100 * u),
                   Qt.point(fig.cx + 1 * u + s, 100 * u)]
        }
    }
    // Body: jacket, coat or dress, with the arms along it
    ShapePath {
        fillColor: fig.coat
        strokeColor: Theme.ink
        strokeWidth: fig.ink
        joinStyle: ShapePath.RoundJoin
        PathPolyline {
            readonly property real u: fig.u
            readonly property real b: fig.longCoat || fig.skirt ? 78 : 58
            readonly property real hem: fig.skirt ? 13 : 10
            path: [Qt.point(fig.cx - 6 * u, 18 * u), Qt.point(fig.cx - 13 * u, 21 * u), Qt.point(fig.cx - 15 * u, 50 * u),
                   Qt.point(fig.cx - hem * u, b * u), Qt.point(fig.cx + hem * u, b * u), Qt.point(fig.cx + 15 * u, 50 * u),
                   Qt.point(fig.cx + 13 * u, 21 * u), Qt.point(fig.cx + 6 * u, 18 * u), Qt.point(fig.cx - 6 * u, 18 * u)]
        }
    }
    // Arms
    ShapePath {
        fillColor: "transparent"
        strokeColor: Theme.ink
        strokeWidth: fig.ink
        PathMove { x: fig.cx - 10 * fig.u; y: 24 * fig.u }
        PathLine { x: fig.cx - 11 * fig.u; y: 50 * fig.u }
        PathMove { x: fig.cx + 10 * fig.u; y: 24 * fig.u }
        PathLine { x: fig.cx + 11 * fig.u; y: 50 * fig.u }
    }
    // Hands
    ShapePath {
        fillColor: fig.skin
        strokeColor: Theme.ink
        strokeWidth: fig.ink
        PathAngleArc { centerX: fig.cx - 13 * fig.u; centerY: 53 * fig.u; radiusX: 2.5 * fig.u; radiusY: 2.5 * fig.u; sweepAngle: 360 }
    }
    ShapePath {
        fillColor: fig.skin
        strokeColor: Theme.ink
        strokeWidth: fig.ink
        PathAngleArc { centerX: fig.cx + 13 * fig.u; centerY: 53 * fig.u; radiusX: 2.5 * fig.u; radiusY: 2.5 * fig.u; sweepAngle: 360 }
    }
    // Head
    ShapePath {
        fillColor: fig.skin
        strokeColor: Theme.ink
        strokeWidth: fig.ink
        PathAngleArc { centerX: fig.cx; centerY: 10 * fig.u; radiusX: 6 * fig.u; radiusY: 7.5 * fig.u; sweepAngle: 360 }
    }
    // Hair, or a hat
    ShapePath {
        fillColor: fig.hat ? fig.legs : fig.hair
        strokeColor: Theme.ink
        strokeWidth: fig.ink
        PathPolyline {
            readonly property real u: fig.u
            path: fig.hat
                  ? [Qt.point(fig.cx - 10 * u, 5 * u), Qt.point(fig.cx - 5 * u, 4 * u), Qt.point(fig.cx - 5 * u, -2 * u),
                     Qt.point(fig.cx + 5 * u, -2 * u), Qt.point(fig.cx + 5 * u, 4 * u), Qt.point(fig.cx + 10 * u, 5 * u),
                     Qt.point(fig.cx - 10 * u, 5 * u)]
                  : [Qt.point(fig.cx - 6.2 * u, 9 * u), Qt.point(fig.cx - 5 * u, 3 * u), Qt.point(fig.cx, 2 * u),
                     Qt.point(fig.cx + 5 * u, 3 * u), Qt.point(fig.cx + 6.2 * u, 9 * u), Qt.point(fig.cx + 3 * u, 5 * u),
                     Qt.point(fig.cx - 6.2 * u, 9 * u)]
        }
    }
}
