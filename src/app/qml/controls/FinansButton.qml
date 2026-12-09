// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

Button {
    id: control
    property color tint: Theme.accent
    property color disabledColor: Theme.surfaceRaised
    property color disabledTextColor: Theme.surfaceTextDim
    font.pixelSize: 16
    font.bold: true
    padding: 12
    contentItem: Text {
        text: control.text
        font: control.font
        color: control.enabled ? "#fff8ec" : control.disabledTextColor
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        implicitWidth: 120
        implicitHeight: 40
        radius: 6
        color: !control.enabled ? control.disabledColor : control.down ? Qt.darker(control.tint, 1.25)
             : control.hovered ? Qt.lighter(control.tint, 1.1) : control.tint
        border.color: control.enabled ? Qt.darker(control.tint, 1.6) : Qt.darker(control.disabledColor, 1.3)
        border.width: 1
    }
}
