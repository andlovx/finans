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
    camera: boardView.driverView ? driverCamera : camera

    readonly property real fillX: boardView.shownFillX
    readonly property real fillY: boardView.shownFillY
    // The printed board's item, for the minimap, and its part to show
    // (without the rim).
    readonly property Item surface: surfaceItem
    readonly property rect surfaceRect: Qt.rect(14 * surfaceItem.k, 14 * surfaceItem.k,
                                                1000 * surfaceItem.k, 1000 * surfaceItem.k)

    // The room round the table, seen from the driver's seat.
    readonly property color roomColor: boardView.roomColor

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
        // Above the horizon (from the driver's seat): the table is behind.
        if (t < 0)
            return null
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
                        boardView.shownRotation, boardView.shownRoll, width, height, scene.camera,
                        driverCamera.position, driverCamera.eulerRotation]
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
        // From the driver's seat: a dim room, into which the far side of
        // the board fades.
        clearColor: scene.boardView.driverView ? scene.roomColor : Theme.table
        antialiasingMode: SceneEnvironment.MSAA
        antialiasingQuality: SceneEnvironment.High
        // What glossy pieces reflect (see Marker3D).
        lightProbe: scene.boardView.glossyPieces ? room : null
        fog: Fog {
            enabled: scene.boardView.driverView
            color: scene.roomColor
            depthEnabled: true
            depthNear: 250
            depthFar: 1400
            depthCurve: 1.2
        }
        probeExposure: 0.9
    }
    Texture {
        id: room
        textureData: RoomProbe {}
    }

    // Looks at the point of the board the view is centred on, from straight
    // above on the flat board and from 90 - tiltAngle degrees above when it
    // is tilted, rolled about its line of sight by shownRoll,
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
        // Leaning far back, the far edge is well beyond the centre.
        clipFar: distance * 3 + 2000
        position: Qt.vector3d(scene.boardView.shownX * scene.fillX + distance * Math.cos(rad) * Math.sin(yawRad),
                              distance * Math.sin(rad),
                              scene.boardView.shownY * scene.fillY + distance * Math.cos(rad) * Math.cos(yawRad))
        eulerRotation: Qt.vector3d(-elevation, yaw, -scene.boardView.shownRoll)
    }

    // The driver's seat (BoardView.driverView): in the piece whose turn it
    // is or that walks (BoardView.rider), at the same height in every one,
    // looking out of its front. It goes with the piece, but not up and
    // down in a hop, and turns smoothly where the piece turns.
    PerspectiveCamera {
        id: driverCamera
        // Eye height and how far ahead of the piece's middle, board units
        // (a car is 50 long), and how far it looks down from level.
        readonly property real eyeHeight: 12
        readonly property real ahead: 8
        readonly property real lookDown: 9
        readonly property Item rider: scene.boardView.driverView ? scene.boardView.rider : null
        // Which way it looks, degrees on the board (0 right, 90 down).
        readonly property real heading: scene.boardView.driverHeading
        readonly property real rad: heading * Math.PI / 180
        // Where the driver looks: ahead, or round (BoardView.lookYaw).
        readonly property real gaze: (heading + scene.boardView.lookYaw) * Math.PI / 180
        position: rider ? Qt.vector3d(rider.centerX + Math.cos(rad) * ahead, eyeHeight,
                                      rider.centerY + Math.sin(rad) * ahead)
                        : Qt.vector3d(500, eyeHeight, 500)
        // The camera looks down -z; turned by y it looks along the heading.
        // A plane leans into its turns (BoardView.bank).
        eulerRotation: Qt.vector3d(-lookDown - scene.boardView.lookPitch, -heading - scene.boardView.lookYaw - 90,
                                   -scene.boardView.bank)
        fieldOfView: 55
        clipNear: 1
        clipFar: 5000
    }

    // From the driver's seat the board is seen from close: a sharper picture
    // of the part of it round and ahead of the piece ridden in, over the
    // board's. Five times as fine as the board's own picture.
    Model {
        id: detail
        readonly property real size: 200
        readonly property int pixels: 4096
        // Round the piece ridden in and ahead where the driver looks, moved
        // in steps (each move
        // draws it again).
        readonly property real step: size / 8
        readonly property real centreX: driverCamera.rider
            ? Math.round((driverCamera.rider.centerX + Math.cos(driverCamera.gaze) * size * 0.3) / step) * step : -1000
        readonly property real centreY: driverCamera.rider
            ? Math.round((driverCamera.rider.centerY + Math.sin(driverCamera.gaze) * size * 0.3) / step) * step : -1000
        visible: scene.boardView.driverView
        source: "#Rectangle"
        position: Qt.vector3d(centreX, 0.05, centreY)
        eulerRotation.x: -90
        scale: Qt.vector3d(size / 100, size / 100, 1)
        materials: PrincipledMaterial {
            lighting: PrincipledMaterial.NoLighting
            baseColorMap: Texture {
                // No mipmaps: seen this flat, the GPU (with no anisotropic
                // filtering here) would take a coarser one, as blurred as
                // the board's own picture.
                generateMipmaps: false
                // Drawn as large as the picture: the 3D board draws an item
                // at its own size.
                sourceItem: Item {
                    width: detail.pixels
                    height: detail.pixels
                    clip: true
                    // The board's items only while riding.
                    Loader {
                        active: scene.boardView.driverView
                        transform: Scale { xScale: detail.pixels / detail.size; yScale: detail.pixels / detail.size }
                        x: (detail.size / 2 - detail.centreX) * detail.pixels / detail.size
                        y: (detail.size / 2 - detail.centreY) * detail.pixels / detail.size
                        sourceComponent: BoardSurface {
                            hoveredSquare: scene.hoveredSquare
                            route: scene.boardView.shownRoute
                        }
                    }
                }
            }
        }
    }

    // The table round the board, seen from the driver's seat.
    Model {
        visible: scene.boardView.driverView
        source: "#Rectangle"
        position: Qt.vector3d(500, -0.5, 500)
        eulerRotation.x: -90
        scale: Qt.vector3d(60, 60, 1)
        materials: PrincipledMaterial {
            baseColor: Theme.table
            roughness: 0.8
        }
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

    // The printed board with its rim (1028 units square), rendered into a
    // large texture so that it stays sharp close up, and shown as printed:
    // unlit.
    Model {
        source: "#Rectangle" // 100 units square, in the x-y plane
        position: Qt.vector3d(500 * scene.fillX, 0, 500 * scene.fillY)
        eulerRotation.x: -90
        scale: Qt.vector3d(1028 / 100 * scene.fillX, 1028 / 100 * scene.fillY, 1)
        materials: PrincipledMaterial {
            lighting: PrincipledMaterial.NoLighting
            baseColorMap: Texture {
                generateMipmaps: true
                mipFilter: Texture.Linear
                // As large as the texture, the board scaled up in it: the
                // 3D board draws an item at its own size (a layer's
                // textureSize does not count).
                sourceItem: Item {
                    id: surfaceItem
                    // Pixels per board unit.
                    readonly property real k: width / 1028
                    width: 4096
                    height: 4096
                    Item {
                        transform: Scale { xScale: surfaceItem.k; yScale: surfaceItem.k }
                        BoardSurface {
                            x: 14
                            y: 14
                            hoveredSquare: scene.hoveredSquare
                            route: scene.boardView.shownRoute
                        }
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

    // From the driver's seat, a signpost at every square, facing the
    // driver coming along the track: its number and name, and its owner's
    // pennant (Signpost3D). Only there: from above they would be clutter.
    Repeater3D {
        model: scene.boardView.driverView ? scene.boardView.squareData : []
        Signpost3D {
            required property var modelData
            sq: modelData
            // The way the track comes in: from the square before.
            heading: scene.boardView.headingAt(modelData.number > 1 ? modelData.number - 1
                                                                    : scene.boardView.squareData.length)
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
            // Not the piece ridden in: seen from inside. A bankrupt
            // player's piece leaves the board.
            visible: known && !(scene.boardView.driverView && marker === scene.boardView.rider) && opacity > 0
            opacity: known && marker.bankrupt ? 0 : 1
            Behavior on opacity { NumberAnimation { duration: 600 } }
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

            // From the driver's seat, a tag over the piece with its
            // player's name, turned to face the driver and larger the
            // further off it is, so that it can be read. In board units
            // over the piece (whose node is at half scale).
            Node {
                id: tag
                visible: piece.known && scene.boardView.driverView
                readonly property vector3d eye: driverCamera.position
                readonly property real dx: eye.x - piece.position.x
                readonly property real dz: eye.z - piece.position.z
                readonly property real away: Math.hypot(dx, dz)
                readonly property real grow: Math.max(1, away / 140)
                readonly property var player: piece.known ? GameController.players[piece.marker.playerId] : undefined
                y: (24 + 4 * grow + (piece.known ? piece.marker.hop * 10 : 0)) * 2
                // Its face (+z) towards the eye.
                eulerRotation.y: Math.atan2(dx, dz) * 180 / Math.PI
                // 0.1 board units a pixel, at half scale.
                scale: Qt.vector3d(0.2 * grow, 0.2 * grow, 0.2 * grow)
                Rectangle {
                    x: -width / 2
                    y: -height / 2
                    width: nameText.implicitWidth + 36
                    height: 60
                    radius: 30
                    color: Qt.rgba(0.075, 0.09, 0.125, 0.85)
                    border.color: piece.known ? GameController.markerColor(piece.marker.markerId) : "white"
                    border.width: 6
                    antialiasing: true
                    Text {
                        id: nameText
                        anchors.centerIn: parent
                        text: tag.player ? tag.player.name : ""
                        color: "white"
                        font.pixelSize: 34
                        font.bold: true
                    }
                }
            }
        }
    }
}
