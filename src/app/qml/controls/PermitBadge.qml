// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A site permit's letter (A or B), in the red of the permit squares,
// beside a purchase or building that uses it (rule h). Fainter once the
// permit is in use this turn.
Rectangle {
    id: badge
    property string permit
    property bool inUse: false
    visible: permit.length > 0
    implicitWidth: 26
    implicitHeight: 26
    radius: 4
    color: Theme.bankRed
    border.color: "#fff6e8"
    border.width: inUse ? 0 : 1
    opacity: inUse ? 0.6 : 1
    Text {
        anchors.centerIn: parent
        text: badge.permit
        font.pixelSize: 15
        font.bold: true
        color: "#fff6e8"
    }
}
