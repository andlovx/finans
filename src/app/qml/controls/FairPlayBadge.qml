// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import Finans

// The fair play check's result as a shield (core/fairplay.h): green with a
// tick when the game went fair, red with an exclamation mark when the check
// failed. Clicked, it tells the whole of it.
ToolButton {
    id: control
    property bool ok: true
    implicitWidth: 44
    implicitHeight: 44
    focusPolicy: Qt.NoFocus
    Accessible.name: control.ok ? qsTr("Fair play checked") : qsTr("Fair play check failed")
    ToolTip.visible: hovered
    ToolTip.delay: 400
    ToolTip.text: (control.ok ? qsTr("Fair play checked") : qsTr("Fair play check failed")) + " · " + qsTr("Click for details")

    contentItem: Item {
        Shape {
            anchors.centerIn: parent
            width: 28
            height: 32
            preferredRendererType: Shape.CurveRenderer
            // The shield: flat on top, coming to a point below.
            ShapePath {
                strokeColor: Qt.lighter(control.ok ? Theme.arrowGreen : Theme.bankRed, 1.4)
                strokeWidth: 1.5
                fillColor: control.ok ? Theme.arrowGreen : Theme.bankRed
                joinStyle: ShapePath.RoundJoin
                startX: 14; startY: 1
                PathLine { x: 27; y: 5 }
                PathLine { x: 27; y: 15 }
                PathQuad { x: 14; y: 31; controlX: 26; controlY: 26 }
                PathQuad { x: 1; y: 15; controlX: 2; controlY: 26 }
                PathLine { x: 1; y: 5 }
                PathLine { x: 14; y: 1 }
            }
            // A tick,
            ShapePath {
                strokeColor: control.ok ? "white" : "transparent"
                strokeWidth: 3
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                startX: 8; startY: 15
                PathLine { x: 12.5; y: 19.5 }
                PathLine { x: 20; y: 11 }
            }
            // or an exclamation mark.
            ShapePath {
                strokeColor: control.ok ? "transparent" : "white"
                strokeWidth: 3
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                startX: 14; startY: 8
                PathLine { x: 14; y: 17 }
                PathMove { x: 14; y: 22.5 }
                PathLine { x: 14; y: 22.6 }
            }
        }
    }
    background: Rectangle {
        radius: 8
        color: control.down ? Theme.surfaceSelected : control.hovered ? Theme.surfaceHover : "transparent"
    }
}
