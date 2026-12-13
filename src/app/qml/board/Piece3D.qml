// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// A piece or a building as it stands on the board, with its soft shadow:
// the models of src/app/qml/board/pieces, in model units (the car is 100
// long), standing on y = 0. A piece faces `heading` (degrees on the board:
// 0 right, 90 down; the scene's x is the board's x, its z the board's y);
// a building (kind house, shop or factory) faces +z at heading 0. Shown on
// the 3D board (Board3D), or in a view of its own (Marker3D) for the
// pictures of it.
Node {
    id: piece
    property string kind: "car"
    property color color: "#1c3394"
    property real heading: 0
    // 0 on the board, 1 at the top of a hop between squares.
    property real lift: 0
    property bool shadowVisible: true
    property bool glossy: false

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
        visible: piece.shadowVisible
        position: Qt.vector3d((piece.flying ? 16 : 7) + piece.lift * 8, 0.3, (piece.flying ? 14 : 6) + piece.lift * 6)
        eulerRotation.y: -piece.heading
        opacity: (piece.flying ? 0.6 : 1) * (1 - piece.lift * 0.4)
        Repeater3D {
            model: piece.footprint
            Model {
                required property vector4d modelData
                readonly property real shrink: 1 - piece.lift * 0.2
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
        eulerRotation.y: -piece.heading
        y: piece.lift * 22
        Car3D {
            glossy: piece.glossy
            visible: piece.kind === "car"
            color: piece.color
        }
        Train3D {
            glossy: piece.glossy
            visible: piece.kind === "train"
            color: piece.color
        }
        Boat3D {
            glossy: piece.glossy
            visible: piece.kind === "boat"
            scale: Qt.vector3d(1.15, 1.15, 1.15)
            color: piece.color
        }
        Plane3D {
            glossy: piece.glossy
            visible: piece.kind === "plane"
            y: 22
            color: piece.color
        }
        House3D {
            glossy: piece.glossy
            visible: piece.kind === "house"
            color: piece.color
        }
        Shop3D {
            glossy: piece.glossy
            visible: piece.kind === "shop"
            color: piece.color
        }
        Factory3D {
            glossy: piece.glossy
            visible: piece.kind === "factory"
            color: piece.color
        }
    }
}
