// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// A house in the owner's colour: the mark of a building on a plot.
Shape {
    id: mark
    property real size: 12
    property color color: Theme.accent
    width: size
    height: size
    ShapePath {
        fillColor: mark.color
        strokeColor: Theme.paper
        strokeWidth: 1.5
        joinStyle: ShapePath.MiterJoin
        PathPolyline {
            readonly property real u: mark.size
            path: [Qt.point(0, u * 0.45), Qt.point(u * 0.5, 0), Qt.point(u, u * 0.45), Qt.point(u * 0.85, u * 0.45),
                   Qt.point(u * 0.85, u), Qt.point(u * 0.15, u), Qt.point(u * 0.15, u * 0.45), Qt.point(0, u * 0.45)]
        }
    }
}
