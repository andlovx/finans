// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// A player's piece in 3D: a small view of its own, with a clear background,
// looking at the piece from a little above. The piece turns to face where it
// is going (`heading`, degrees on the board: 0 right, 90 down).
View3D {
    id: view3d
    property string kind: "car"
    property color color: "#2747c9"
    property real heading: 180
    // How far above the board the camera looks down from, in degrees.
    property real elevation: 50
    // Pixels per model unit; the car is 100 units long.
    property real magnification: 0.56

    Behavior on heading { RotationAnimation { duration: 260; direction: RotationAnimation.Shortest } }
    Behavior on elevation { NumberAnimation { duration: 500; easing.type: Easing.InOutQuad } }

    environment: SceneEnvironment {
        backgroundMode: SceneEnvironment.Transparent
        antialiasingMode: SceneEnvironment.MSAA
        antialiasingQuality: SceneEnvironment.High
    }

    OrthographicCamera {
        readonly property real rad: view3d.elevation * Math.PI / 180
        position: Qt.vector3d(0, 20 + 400 * Math.sin(rad), 400 * Math.cos(rad))
        eulerRotation.x: -view3d.elevation
        horizontalMagnification: view3d.magnification
        verticalMagnification: view3d.magnification
    }

    // A key light from the upper left, a softer one from the viewer's side,
    // and plenty of ambient light: there is no room around the piece to
    // reflect.
    DirectionalLight {
        eulerRotation.x: -55
        eulerRotation.y: -35
        brightness: 1.3
        ambientColor: Qt.rgba(0.5, 0.5, 0.55, 1)
    }
    DirectionalLight {
        eulerRotation.x: -25
        eulerRotation.y: 20
        brightness: 0.55
    }

    Node {
        // The board's y goes down the screen, the scene's z towards the viewer.
        eulerRotation.y: -view3d.heading
        Car3D {
            visible: view3d.kind === "car"
            color: view3d.color
        }
    }
}
