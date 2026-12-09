// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A tab of a side-panel section: bold text, underlined when current, and
// an optional count badge.
AbstractButton {
    id: tabButton
    property bool current: false
    property int badge: 0 // unread count shown beside the text, 0 for none
    contentItem: Row {
        spacing: 5
        Text {
            text: tabButton.text
            font.pixelSize: 13
            font.bold: true
            color: tabButton.current ? Theme.surfaceText : Theme.surfaceTextDim
        }
        Rectangle {
            visible: tabButton.badge > 0
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(height, badgeText.implicitWidth + 8)
            height: 16
            radius: 8
            color: Theme.accent
            Text {
                id: badgeText
                anchors.centerIn: parent
                text: tabButton.badge
                font.pixelSize: 10
                font.bold: true
                color: "#fff8ec"
            }
        }
    }
    background: Rectangle {
        y: parent.height + 1
        height: 2
        color: tabButton.current ? Theme.accent : "transparent"
    }
}
