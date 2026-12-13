// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A building on a plot: a green house, red shop or black factory as in the
// original box (Theme.buildingColor), drawn in 3D like the pieces (Marker3D), or as pictures of it where the
// board cannot draw in 3D or the "3D pieces" setting is off. Its base stands
// in the middle of the item; `scale` sizes it. At heading 0 its front faces
// down the board.
Item {
    id: building
    property string kind: "house" // house, shop or factory
    property real heading: 0
    // As for PlayerMarker.
    property real tiltAngle: 0
    property bool pictures: false
    property bool glossy: false
    property real detail: 1

    readonly property bool in3D: !pictures && GraphicsInfo.api !== GraphicsInfo.Software
    // Always seen from 52 degrees above, as on the tilted board: from
    // straight above a building would show only its roof. On the tilted
    // board it is stretched back up to make up for the board's lean.
    readonly property real elevation: 52
    readonly property real stretch: 1 / Math.cos(tiltAngle * Math.PI / 180)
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
            // About the base, as PlayerMarker does for the pieces.
            transform: Scale {
                origin.x: width / 2
                origin.y: height / 2 + 20 * Math.cos(elevation * Math.PI / 180) * magnification * scale
                yScale: building.stretch
            }
        }
    }

    // The pictures (MarkerStudio), seen from 52 degrees above in the nearest
    // of four directions, stretched like the 3D building.
    Image {
        visible: !building.in3D
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -building.baseBelowCentre
        width: 72
        height: 72
        source: visible ? GameController.buildingSource(building.kind, building.heading) : ""
        sourceSize: Qt.size(width * 2, height * 2)
        smooth: true
        mipmap: true
        transform: Scale {
            origin.x: width / 2
            origin.y: height / 2 + building.baseBelowCentre
            yScale: building.stretch
        }
    }
}
