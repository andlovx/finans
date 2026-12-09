// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// A thin zigzag line across the box, like the edging printed on the bank's
// blue and red squares. Runs along the box's longer side.
Shape {
    id: zz
    property color color: Theme.cream

    ShapePath {
        strokeColor: zz.color
        strokeWidth: Math.max(0.5, Math.min(zz.width, zz.height) * 0.16)
        fillColor: "transparent"
        joinStyle: ShapePath.MiterJoin
        PathPolyline {
            path: {
                const horizontal = zz.width >= zz.height
                const len = horizontal ? zz.width : zz.height
                const amp = horizontal ? zz.height : zz.width
                if (len <= 0 || amp <= 0)
                    return []
                const n = Math.max(2, Math.min(200, Math.round(len / (amp * 1.6))))
                const pts = []
                for (let i = 0; i <= n; ++i) {
                    const u = len * i / n
                    const v = i % 2 ? amp * 0.15 : amp * 0.85
                    pts.push(horizontal ? Qt.point(u, v) : Qt.point(v, u))
                }
                return pts
            }
        }
    }
}
