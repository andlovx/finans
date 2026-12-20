// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import Finans

// A magnifying glass that opens a search, sized like a dialog's close
// button. `active` while the search is open.
ToolButton {
    id: control
    property bool active: false
    implicitWidth: 36
    implicitHeight: 36
    focusPolicy: Qt.NoFocus
    Accessible.name: qsTr("Search")
    ToolTip.visible: hovered
    ToolTip.delay: 600
    ToolTip.text: qsTr("Search (Ctrl+F)")

    contentItem: Item {
        Shape {
            anchors.centerIn: parent
            width: 18
            height: 18
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: control.active ? Theme.accent : Theme.surfaceText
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
    background: Rectangle {
        radius: 6
        color: control.down ? Theme.surfaceSelected : control.hovered || control.active ? Theme.surfaceHover : "transparent"
    }
}
