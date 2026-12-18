// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick

// A soft shadow a little below a card, for the cards of the menu window,
// which float on the desktop. Put it inside the card: it fills it and draws
// behind it.
Item {
    id: shadow
    property real radius: parent ? parent.radius : 10
    anchors.fill: parent
    z: -1

    Repeater {
        model: 6
        Rectangle {
            readonly property real spread: (index + 1) * 3
            anchors.fill: parent
            anchors.leftMargin: -spread
            anchors.rightMargin: -spread
            anchors.topMargin: -spread + 4
            anchors.bottomMargin: -spread - 4
            radius: shadow.radius + spread
            color: Qt.rgba(0, 0, 0, 0.06)
        }
    }
}
