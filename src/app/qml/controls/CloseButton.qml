// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// The cross that closes a dialog.
HeaderButton {
    id: control
    Accessible.name: qsTr("Close")

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: control.iconColor
            strokeWidth: 2
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            PathMove { x: 2.5; y: 2.5 }
            PathLine { x: 15.5; y: 15.5 }
            PathMove { x: 15.5; y: 2.5 }
            PathLine { x: 2.5; y: 15.5 }
        }
    }
}
