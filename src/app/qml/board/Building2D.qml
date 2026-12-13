// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A building on a plot of the flat board (Board2D): a green house, red
// shop or black factory as in the original box (Theme.buildingColor), drawn
// in 3D like the pieces (Marker3D), or as pictures of it where the board
// cannot draw in 3D or the "3D pieces" setting is off. Its base stands in
// the middle of the item; `scale` sizes it. At heading 0 its front faces
// down the board.
Item {
    id: building
    property string kind: "house" // house, shop or factory
    property real heading: 0
    // As for Piece2D.
    property real tiltAngle: 0
    property bool pictures: false
    property bool glossy: false
    property real detail: 1

    readonly property bool in3D: !pictures && GraphicsInfo.api !== GraphicsInfo.Software
    // Seen as the board is, like the pieces: from straight above on the
    // flat board, so that only its roof shows, and from 52 degrees above on
    // the tilted one, where Board2D makes it stand upright on the screen
    // (upright()).
    readonly property real elevation: 90 - tiltAngle
    readonly property bool seenFromAbove: tiltAngle < 19
    // The view is centred 20 units above the base, at half a pixel a unit:
    // so far below the middle of the view the base is drawn.
    readonly property real baseBelowCentre: 20 * Math.cos(elevation * Math.PI / 180) * 0.5

    width: 72
    height: 72

    Loader {
        // Only for a building that stands: each one is a 3D view of its own.
        active: building.visible && building.in3D
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -building.baseBelowCentre
        sourceComponent: Marker3D {
            readonly property real detail: Math.max(1, Math.min(4, building.detail * building.scale))
            width: 72 * detail
            height: 72 * detail
            magnification: 0.5 * detail
            scale: 1 / detail
            glossy: building.glossy
            kind: building.kind
            color: Theme.buildingColor(building.kind)
            heading: building.heading
            elevation: building.elevation
        }
    }

    // The pictures (MarkerStudio): from straight above, turned to the
    // heading, on the flat board; on the tilted one seen from 52 degrees
    // above in the nearest of four directions.
    Image {
        visible: !building.in3D && building.seenFromAbove
        anchors.centerIn: parent
        width: 72
        height: 72
        source: visible ? GameController.buildingSource(building.kind, building.heading, true) : ""
        sourceSize: Qt.size(width * 2, height * 2)
        smooth: true
        mipmap: true
        rotation: building.heading
    }
    Image {
        visible: !building.in3D && !building.seenFromAbove
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -20 * Math.cos(52 * Math.PI / 180) * 0.5
        width: 72
        height: 72
        source: visible ? GameController.buildingSource(building.kind, building.heading, false) : ""
        sourceSize: Qt.size(width * 2, height * 2)
        smooth: true
        mipmap: true
    }
}
