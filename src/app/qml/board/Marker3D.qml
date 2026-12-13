// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// A player's piece in 3D: a small view of its own, with a clear background,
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

    // The shadow on the board: soft patches the shape of the piece's
    // footprint, turned with it and moved away from the light. Each patch is
    // its centre along and across the piece and its length and width, in
    // hundreds of units. The plane, flying higher, casts a fainter shadow
    // further off.
    readonly property var footprint: kind === "boat" ? [Qt.vector4d(0, 0, 1.93, 0.51)]
                                   : kind === "plane" ? [Qt.vector4d(0, 0, 1.4, 0.2), Qt.vector4d(-0.06, 0, 0.42, 0.98),
                                                         Qt.vector4d(-0.52, 0, 0.2, 0.44)]
                                   : kind === "house" ? [Qt.vector4d(0, 0, 0.48, 0.44)]
                                   : kind === "shop" ? [Qt.vector4d(0, 0.03, 0.56, 0.44)]
                                   : kind === "factory" ? [Qt.vector4d(0, 0, 0.6, 0.42)]
                                   : [Qt.vector4d(0, 0, 1.22, 0.62)]
    readonly property bool flying: kind === "plane"
    Node {
        visible: view3d.shadowVisible
        position: Qt.vector3d((view3d.flying ? 16 : 7) + view3d.lift * 8, 0.3, (view3d.flying ? 14 : 6) + view3d.lift * 6)
        eulerRotation.y: -view3d.heading
        opacity: (view3d.flying ? 0.6 : 1) * (1 - view3d.lift * 0.4)
        Repeater3D {
            model: view3d.footprint
            Model {
                required property vector4d modelData
                readonly property real shrink: 1 - view3d.lift * 0.2
                source: "#Rectangle"
                position: Qt.vector3d(modelData.x * 100 * shrink, 0, modelData.y * 100 * shrink)
                eulerRotation.x: -90
                scale: Qt.vector3d(modelData.z * shrink, modelData.w * shrink, 1)
                materials: shadowMaterial
            }
        }
    }
    PrincipledMaterial {
        id: shadowMaterial
        lighting: PrincipledMaterial.NoLighting
        // Rounded rectangles one inside the other: dark in the middle,
        // fading out at the edges.
        baseColorMap: Texture {
            sourceItem: Item {
                width: 128
                height: 64
                Repeater {
                    model: 5
                    Rectangle {
                        required property int index
                        anchors.centerIn: parent
                        width: parent.width - index * 12
                        height: parent.height - index * 9
                        radius: height / 2
                        color: Qt.rgba(0, 0, 0, 0.13)
                    }
                }
            }
        }
        alphaMode: PrincipledMaterial.Blend
    }
    Node {
        // The board's y goes down the screen, the scene's z towards the viewer.
        eulerRotation.y: -view3d.heading
        y: view3d.lift * 22
        Car3D {
            glossy: view3d.glossy
            visible: view3d.kind === "car"
            color: view3d.color
        }
        Train3D {
            glossy: view3d.glossy
            visible: view3d.kind === "train"
            color: view3d.color
        }
        Boat3D {
            glossy: view3d.glossy
            visible: view3d.kind === "boat"
            scale: Qt.vector3d(1.15, 1.15, 1.15)
            color: view3d.color
        }
        Plane3D {
            glossy: view3d.glossy
            visible: view3d.kind === "plane"
            y: 22
            color: view3d.color
        }
        House3D {
            glossy: view3d.glossy
            visible: view3d.kind === "house"
            color: view3d.color
        }
        Shop3D {
            glossy: view3d.glossy
            visible: view3d.kind === "shop"
            color: view3d.color
        }
        Factory3D {
            glossy: view3d.glossy
            visible: view3d.kind === "factory"
            color: view3d.color
        }
    }
}
