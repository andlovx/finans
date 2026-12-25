// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A plot: type and price, the street band, the buildings.
Item {
    id: root
    required property Item face // the SquareFace: the square and its helpers

    readonly property real h: face.sideways ? 0.4 : 0.3 // more room for the type when side by side
    readonly property rect head: face.part(0, h)
    readonly property rect band: face.part(h, h + 0.13)
    readonly property rect pic: face.part(h + 0.13, 1)
    BoardPrint {
        face: root.face
        box: parent.head
        text: face.printText(face.kindName(face.sq.kind).toUpperCase() + "\n" + GameController.formatMoney(face.sq.price))
        font.weight: Font.Bold
    }
    Rectangle {
        x: parent.band.x; y: parent.band.y; width: parent.band.width; height: parent.band.height
        color: Theme.groupColor(face.sq.kind)
        Text {
            anchors.centerIn: parent
            width: (face.sideways ? parent.height : parent.width) - face.pad
            height: (face.sideways ? parent.width : parent.height) * 0.9
            rotation: face.sideways ? -90 : 0
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            fontSizeMode: Text.Fit
            minimumPixelSize: 3
            font.pixelSize: 10
            font.family: Theme.printFont
            font.weight: Font.DemiBold
            text: face.sq.name
            color: Theme.cream
        }
    }
    BuildingSketch {
        x: parent.pic.x + face.pad * 0.6
        y: parent.pic.y + face.pad * 0.6
        width: parent.pic.width - face.pad * 1.2
        height: parent.pic.height - face.pad * 1.2
        kind: face.sq.kind
        seed: face.sq.number
    }
}
