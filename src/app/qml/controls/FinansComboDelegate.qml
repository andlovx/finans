// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// An entry in the list of a FinansComboBox: a rounded bar in the accent
// colour under the entry pointed at, and dim text for an entry that cannot
// be picked.
ItemDelegate {
    id: entry
    required property int index
    required property ComboBox combo
    width: ListView.view ? ListView.view.width : implicitWidth
    implicitHeight: 34
    leftPadding: 10
    rightPadding: 10
    text: combo.textAt(index)
    font.pixelSize: 15
    font.bold: combo.currentIndex === index
    highlighted: combo.highlightedIndex === index
    contentItem: Text {
        text: entry.text
        font: entry.font
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
        color: !entry.enabled ? Theme.surfaceTextDim : entry.highlighted ? "#fff8ec" : Theme.surfaceText
    }
    background: Rectangle {
        radius: 4
        color: entry.highlighted && entry.enabled ? Theme.accent : "transparent"
    }
}
