// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A text field that matches FinansButton.
TextField {
    id: control
    font.pixelSize: 15
    color: enabled ? Theme.surfaceText : Theme.surfaceTextDim
    placeholderTextColor: Theme.surfaceTextDim
    selectionColor: Theme.accent
    selectedTextColor: "#fff8ec"
    leftPadding: 12
    rightPadding: 12
    verticalAlignment: TextInput.AlignVCenter
    background: FieldBackground {
        active: control.activeFocus
        hovered: control.hovered
        usable: control.enabled
    }
}
