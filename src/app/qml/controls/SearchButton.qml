// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import Finans

// A magnifying glass that opens a search. `active` while the search is open.
HeaderButton {
    id: control
    Accessible.name: qsTr("Search")
    ToolTip.visible: hovered
    ToolTip.delay: 600
    ToolTip.text: qsTr("Search (Ctrl+F)")

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: control.iconColor
            strokeWidth: 2
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            // The glass
            PathAngleArc { centerX: 7.5; centerY: 7.5; radiusX: 6; radiusY: 6; startAngle: 0; sweepAngle: 360 }
            // and the handle.
            PathMove { x: 12; y: 12 }
            PathLine { x: 17; y: 17 }
        }
    }
}
