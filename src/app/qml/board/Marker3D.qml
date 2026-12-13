// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// A player's piece in 3D: a small view of its own, with a clear background,
// for the pictures of the pieces and buildings (MarkerStudio),
// looking at the piece from a little above. The piece turns to face where it
// is going (`heading`, degrees on the board: 0 right, 90 down), and casts a
// soft shadow on the board away from the light. It also shows the buildings
// on the plots (kind house, shop or factory), which face +z, down the board,
// at heading 0.
View3D {
    id: view3d
    property string kind: "car"
    property color color: "#1c3394"
    property real heading: 180
    // How far above the board the camera looks down from, in degrees.
    property real elevation: 50
    // Pixels per model unit at the piece; the car is 100 units long.
    property real magnification: 0.56
    // 0 on the board, 1 at the top of a hop between squares.
    property real lift: 0
    // The height the camera aims at, and whether the piece casts a shadow
    // (not in a picture of it: see MarkerStudio).
    property real centre: 20
    property bool shadowVisible: true
    // Polished pieces, reflecting a room around them (the "Glossy pieces"
    // setting).
    property bool glossy: false

    Behavior on heading { RotationAnimation { duration: 260; direction: RotationAnimation.Shortest } }

    environment: SceneEnvironment {
        backgroundMode: SceneEnvironment.Transparent
        antialiasingMode: SceneEnvironment.MSAA
        antialiasingQuality: SceneEnvironment.High
        // What a glossy piece reflects: a room round it (RoomProbe). It also
        // lights the piece a little from all round.
        lightProbe: view3d.glossy ? room : null
        probeExposure: 0.9
    }
    Texture {
        id: room
        textureData: RoomProbe {}
    }

    // A long lens: a little perspective, so the near side of the piece is a
    // little larger than the far one, framed as `magnification` asks.
    PerspectiveCamera {
        readonly property real rad: view3d.elevation * Math.PI / 180
        readonly property real distance: view3d.height / view3d.magnification / 2 / Math.tan(fieldOfView * Math.PI / 360)
        fieldOfView: 20
        clipNear: 10
        clipFar: distance * 2
        position: Qt.vector3d(0, view3d.centre + distance * Math.sin(rad), distance * Math.cos(rad))
        eulerRotation.x: -view3d.elevation
    }

    // The light comes from the upper left and somewhat from behind the
    // piece, as from a lamp over the table: faces turned away from it are
    // darker, which gives the piece its shape. Little ambient light, a weak
    // fill from the viewer's side and a rim light from behind.
    DirectionalLight {
        id: keyLight
        eulerRotation.x: -50
        eulerRotation.y: -40
        brightness: 1.6
        ambientColor: Qt.rgba(0.22, 0.22, 0.26, 1)
    }
    DirectionalLight {
        eulerRotation.x: -15
        eulerRotation.y: 25
        brightness: 0.35
    }
    DirectionalLight {
        eulerRotation.x: -30
        eulerRotation.y: 160
        brightness: 0.45
    }

    Piece3D {
        kind: view3d.kind
        color: view3d.color
        heading: view3d.heading
        lift: view3d.lift
        shadowVisible: view3d.shadowVisible
        glossy: view3d.glossy
    }
}
