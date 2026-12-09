// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A small round toggle button, tinted when selected.
AbstractButton {
    id: chip
    property bool selected: false
    property color tint: Theme.accent
    font.pixelSize: 12
    padding: 4
    leftPadding: 9
    rightPadding: 9
    contentItem: Text {
        text: chip.text
        font: chip.font
        color: chip.selected ? "#fff8ec" : Theme.surfaceTextDim
    }
    background: Rectangle {
        radius: height / 2
        color: chip.selected ? Qt.darker(chip.tint, 1.15) : chip.hovered ? Theme.surfaceHover : Theme.surfaceRaised
        border.color: chip.selected ? Qt.darker(chip.tint, 1.5) : Theme.surfaceBorder
    }
}
