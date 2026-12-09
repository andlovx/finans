// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The price, or the entrance money waiting on the place instead.
Item {
    id: root
    required property Item face // the SquareFace

    property rect box
    x: box.x; y: box.y; width: box.width; height: box.height
    BoardPrint {
        face: root.face
        box: Qt.rect(0, 0, parent.width, parent.height)
        visible: face.sq.price > 0 && face.pool <= 0
        text: face.print(GameController.formatMoney(face.sq.price))
        size: 10
    }
    Rectangle {
        visible: face.pool > 0
        anchors.centerIn: parent
        width: Math.min(parent.width, poolText.implicitWidth + 8)
        height: poolText.implicitHeight + 2
        radius: height / 2
        color: Theme.ink
        Text {
            id: poolText
            anchors.centerIn: parent
            text: GameController.formatMoney(face.pool)
            font.family: Theme.printFont
            font.pixelSize: Math.max(5, Math.min(10, face.height * 0.18))
            font.bold: true
            color: Theme.paper
        }
    }
}
