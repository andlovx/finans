// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// The board in 3D: one scene seen by one camera. The printed board
// (BoardSurface) lies on the table as a flat surface; the pieces and the
// buildings stand on it as models (Piece3D), lit by one lamp, so that they
// are all seen in true perspective from wherever the camera is. The camera
// follows the board view's mode, zoom and tilt (`boardView`), and the pieces
// stand where its walkers (PieceWalker) are. Board2D is the flat board.
//
// Scene units are board units: the scene's x is the board's x, its z the
// board's y, and y points up from the board. On a board stretched to fill
// the view, x and z are stretched with it, the pieces are not.
View3D {
    id: scene
    required property Item boardView
    camera: camera

    readonly property real fillX: boardView.shownFillX
    readonly property real fillY: boardView.shownFillY
    // The printed board's item, for the minimap, and its part to show
    // (without the rim).
    readonly property Item surface: surfaceItem
    readonly property rect surfaceRect: Qt.rect(14, 14, 1000, 1000)

    // A tap on a square, and a double tap.
    signal squareActivated(int number)
    signal squareFocusRequested(int number)

    // The board point (board units) under view point (x, y): where the ray
    // from the camera through it meets the table, or null if it misses.
    function boardPointAt(x, y) {
        const a = mapTo3DScene(Qt.vector3d(x, y, 0))
        const b = mapTo3DScene(Qt.vector3d(x, y, 100))
        const dy = b.y - a.y
        if (Math.abs(dy) < 1e-9)
            return null
        const t = -a.y / dy
        return Qt.point((a.x + (b.x - a.x) * t) / fillX, (a.z + (b.z - a.z) * t) / fillY)
    }
    // The square under view point (x, y), or 0.
    function squareAt(x, y) {
        const p = boardPointAt(x, y)
        return p ? boardView.squareAtPoint(p.x, p.y) : 0
    }

    // The squares answer the pointer as on the flat board: lighter under
    // it, details on a tap, a close look on a double tap.
    readonly property int hoveredSquare: {
        // Follows the camera as well as the pointer.
        const camera = [boardView.shownX, boardView.shownY, boardView.shownZoom, boardView.tiltAngle,
                        boardView.shownRotation, width, height]
        return hover.hovered ? squareAt(hover.point.position.x, hover.point.position.y) : 0
    }
    HoverHandler { id: hover }
    TapHandler {
        onTapped: (eventPoint) => {
            const n = scene.squareAt(eventPoint.position.x, eventPoint.position.y)
            if (n > 0)
                scene.squareActivated(n)
        }
        onDoubleTapped: (eventPoint) => {
            const n = scene.squareAt(eventPoint.position.x, eventPoint.position.y)
            if (n > 0)
                scene.squareFocusRequested(n)
        }
    }

    environment: SceneEnvironment {
        backgroundMode: SceneEnvironment.Color
        clearColor: Theme.table
        antialiasingMode: SceneEnvironment.MSAA
        antialiasingQuality: SceneEnvironment.High
        // What glossy pieces reflect (see Marker3D).
        lightProbe: scene.boardView.glossyPieces ? room : null
        probeExposure: 0.9
    }
    Texture {
        id: room
        textureData: RoomProbe {}
    }

    // Looks at the point of the board the view is centred on, from straight
    // above on the flat board and from 52 degrees above when it is tilted,
    // from as far away as makes a board unit there `shownZoom` pixels. To
    // turn the board clockwise on the screen it goes round it anticlockwise
    // (seen from above): turned 90 degrees it looks from the board's right
    // edge towards its left.
    PerspectiveCamera {
        id: camera
        readonly property real elevation: 90 - scene.boardView.tiltAngle
        readonly property real rad: elevation * Math.PI / 180
        readonly property real yaw: scene.boardView.shownRotation
        readonly property real yawRad: yaw * Math.PI / 180
        readonly property real distance: scene.height / 2 / Math.tan(fieldOfView * Math.PI / 360)
                                         / Math.max(0.01, scene.boardView.shownZoom)
        fieldOfView: 30
        clipNear: distance * 0.2
        clipFar: distance * 3
        position: Qt.vector3d(scene.boardView.shownX * scene.fillX + distance * Math.cos(rad) * Math.sin(yawRad),
                              distance * Math.sin(rad),
                              scene.boardView.shownY * scene.fillY + distance * Math.cos(rad) * Math.cos(yawRad))
        eulerRotation: Qt.vector3d(-elevation, yaw, 0)
    }

    // The lamp over the table, as in Marker3D.
    DirectionalLight {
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

    // The printed board with its rim, rendered into a large texture so that
    // it stays sharp close up, and shown as printed: unlit.
    Model {
        source: "#Rectangle" // 100 units square, in the x-y plane
        position: Qt.vector3d(500 * scene.fillX, 0, 500 * scene.fillY)
        eulerRotation.x: -90
        scale: Qt.vector3d(surfaceItem.width / 100 * scene.fillX, surfaceItem.height / 100 * scene.fillY, 1)
        materials: PrincipledMaterial {
            lighting: PrincipledMaterial.NoLighting
            baseColorMap: Texture {
                generateMipmaps: true
                mipFilter: Texture.Linear
                sourceItem: Item {
                    id: surfaceItem
                    // The board and its 14-unit rim.
                    width: 1028
                    height: 1028
                    layer.enabled: true
                    layer.textureSize: Qt.size(4096, 4096)
                    layer.smooth: true
                    BoardSurface {
                        x: 14
                        y: 14
                        hoveredSquare: scene.hoveredSquare
                    }
                }
            }
        }
    }

    // The buildings on the plots: green houses, red shops, black factories.
    Repeater3D {
        model: scene.boardView.squareData
        Node {
            id: building
            required property var modelData
            readonly property var spot: scene.boardView.buildingSpot(modelData)
            visible: GameController.buildings[modelData.number] !== undefined && !!modelData.building
            position: Qt.vector3d(spot.x * scene.fillX, 0, spot.y * scene.fillY)
            // The house is about 46 model units wide, `size` on the board.
            scale: Qt.vector3d(spot.size / 46, spot.size / 46, spot.size / 46)
            Piece3D {
                kind: building.modelData.building || "house"
                color: Theme.buildingColor(kind)
                heading: building.modelData.labelRotation
                glossy: scene.boardView.glossyPieces
            }
        }
    }

    // The pieces, where their walkers are, half a board unit to a model
    // unit (the car is 50 units long on the board).
    Repeater3D {
        model: scene.boardView.walkerCount
        Node {
            id: piece
            required property int index
            readonly property Item marker: scene.boardView.walkerCount > index ? scene.boardView.walkerAt(index) : null
            readonly property bool known: marker !== null && marker.markerId !== ""
            visible: known
            opacity: known && marker.bankrupt ? 0.3 : 1
            position: known ? Qt.vector3d(marker.centerX * scene.fillX, 0, marker.centerY * scene.fillY)
                            : Qt.vector3d(0, 0, 0)
            scale: Qt.vector3d(0.5, 0.5, 0.5)

            // The ring round the piece whose turn it is, on the board.
            Model {
                visible: piece.known && piece.marker.active
                source: "#Rectangle"
                y: 0.4
                eulerRotation.x: -90
                scale: Qt.vector3d(1.35, 1.35, 1)
                materials: PrincipledMaterial {
                    lighting: PrincipledMaterial.NoLighting
                    alphaMode: PrincipledMaterial.Blend
                    baseColorMap: Texture {
                        sourceItem: Rectangle {
                            width: 128
                            height: 128
                            radius: 64
                            color: "transparent"
                            border.width: 8
                            border.color: piece.known ? GameController.markerColor(piece.marker.markerId) : "transparent"
                        }
                    }
                }
                SequentialAnimation on opacity {
                    running: piece.known && piece.marker.active
                    loops: Animation.Infinite
                    NumberAnimation { from: 0.9; to: 0.2; duration: 700 }
                    NumberAnimation { from: 0.2; to: 0.9; duration: 700 }
                }
            }

            Piece3D {
                kind: piece.known ? piece.marker.kind : "car"
                color: piece.known ? GameController.markerColor(piece.marker.markerId) : "black"
                heading: piece.known ? piece.marker.heading : 0
                Behavior on heading { RotationAnimation { duration: 260; direction: RotationAnimation.Shortest } }
                lift: piece.known ? piece.marker.hop : 0
                glossy: scene.boardView.glossyPieces
            }
        }
    }
}
