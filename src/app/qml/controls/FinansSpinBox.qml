// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A number box that matches FinansButton: the number in a field, with round
// − and + buttons at its ends.
SpinBox {
    id: control
    font.pixelSize: 15
    editable: true
    leftPadding: 44
    rightPadding: 44
    // Port numbers and the like: no thousands separators.
    textFromValue: (value) => String(value)
    valueFromText: (text) => parseInt(text)

    contentItem: TextInput {
        text: control.textFromValue(control.value, control.locale)
        font: control.font
        color: control.enabled ? Theme.surfaceText : Theme.surfaceTextDim
        selectionColor: Theme.accent
        selectedTextColor: "#fff8ec"
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: Qt.ImhDigitsOnly
    }

    down.indicator: Rectangle {
        x: 4
        y: (control.height - height) / 2
        width: 32
        height: control.height - 8
        radius: 4
        color: control.down.pressed ? Qt.darker(Theme.buttonNeutral, 1.25)
             : control.down.hovered ? Qt.lighter(Theme.buttonNeutral, 1.1) : Theme.buttonNeutral
        opacity: enabled ? 1 : 0.4
        Text { anchors.centerIn: parent; text: "−"; color: "#fff8ec"; font.pixelSize: 18; font.bold: true }
    }
    up.indicator: Rectangle {
        x: control.width - width - 4
        y: (control.height - height) / 2
        width: 32
        height: control.height - 8
        radius: 4
        color: control.up.pressed ? Qt.darker(Theme.buttonNeutral, 1.25)
             : control.up.hovered ? Qt.lighter(Theme.buttonNeutral, 1.1) : Theme.buttonNeutral
        opacity: enabled ? 1 : 0.4
        Text { anchors.centerIn: parent; text: "+"; color: "#fff8ec"; font.pixelSize: 18; font.bold: true }
    }

    background: FieldBackground {
        implicitWidth: 150
        active: control.activeFocus
        hovered: control.hovered
        usable: control.enabled
    }
}
