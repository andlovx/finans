// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A building on a plot of the flat board (Board2D): a green house, red
// shop or black factory as in the original box (Theme.buildingColor), as
// pictures of its 3D model (MarkerStudio). Its base stands in the middle of
// the item; `scale` sizes it. At heading 0 its front faces down the board.
Item {
    id: building
    property string kind: "house" // house, shop or factory
    property real heading: 0
    // As for Piece2D.
    property real tiltAngle: 0
    property real turn: 0

    // Seen as the board is, like the pieces: from straight above on the
    // flat board, so that only its roof shows, and from 52 degrees above on
    // the tilted one, where Board2D makes it stand upright on the screen
    // (upright()).
    readonly property real elevation: 90 - tiltAngle
    readonly property bool seenFromAbove: tiltAngle < 19
    width: 72
    height: 72

    // The pictures (MarkerStudio): from straight above, turned to the
    // heading, on the flat board; on the tilted one seen from 52 degrees
    // above in the nearest of four directions.
    Image {
        visible: building.seenFromAbove
        anchors.centerIn: parent
        width: 72
        height: 72
        source: visible ? GameController.buildingSource(building.kind, building.heading, true) : ""
        sourceSize: Qt.size(width * 2, height * 2)
        smooth: true
        mipmap: true
        rotation: building.heading + building.turn
    }
    Image {
        visible: !building.seenFromAbove
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -20 * Math.cos(52 * Math.PI / 180) * 0.5
        width: 72
        height: 72
        source: visible ? GameController.buildingSource(building.kind, building.heading + building.turn, false) : ""
        sourceSize: Qt.size(width * 2, height * 2)
        smooth: true
        mipmap: true
    }
}
