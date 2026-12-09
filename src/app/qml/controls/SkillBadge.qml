// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A computer player's level: four rising bars, as many lit as the level
// (Easy one ... Expert four), and the level's name. Without a known level
// (a person's seat the computer took over) it just says "Computer".
Rectangle {
    id: badge
    property int rank: 0       // 1-4, 0 when not known
    property string label: ""  // the level's name
    property color tint: Theme.accent
    property bool showLabel: true
    property int barHeight: 11
    // The tint blended towards white, so that a deep colour still reads on
    // the dark panel.
    function paler(t) {
        return Qt.rgba(tint.r + (1 - tint.r) * t, tint.g + (1 - tint.g) * t, tint.b + (1 - tint.b) * t, 1)
    }

    implicitWidth: row.implicitWidth + 12
    implicitHeight: Math.max(barHeight, labelText.implicitHeight) + 4
    radius: height / 2
    color: Qt.rgba(tint.r, tint.g, tint.b, 0.16)
    border.color: Qt.rgba(tint.r, tint.g, tint.b, 0.55)

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 5
        Row {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            visible: badge.rank > 0
            Repeater {
                model: 4
                Rectangle {
                    required property int index
                    anchors.bottom: parent.bottom
                    width: 3
                    height: badge.barHeight * (index + 2) / 5
                    radius: 1
                    color: index < badge.rank ? badge.paler(0.3) : Qt.rgba(1, 1, 1, 0.18)
                }
            }
        }
        Text {
            id: labelText
            visible: badge.showLabel
            anchors.verticalCenter: parent.verticalCenter
            text: badge.rank > 0 ? badge.label : qsTr("Computer")
            font.pixelSize: 10
            font.bold: true
            color: badge.paler(0.45)
        }
    }

    HoverHandler { id: hover }
    ToolTip.visible: hover.hovered
    ToolTip.delay: 400
    ToolTip.text: badge.rank > 0 ? qsTr("Computer player, level %1 of 4: %2").arg(badge.rank).arg(badge.label)
                                 : qsTr("Computer player")
}
