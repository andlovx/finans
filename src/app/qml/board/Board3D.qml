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
    // From the driver's seat the squares are a road, raised this many
    // board units over the rest of the board; elsewhere the board is flat.
    readonly property real road: boardView.driverView ? 5 : 0
    // The squares' outlines and their number strips', for the road.
    readonly property var roadOutlines: {
        const out = []
        for (const q of boardView.squareData) {
            out.push(q.polygon)
            if (q.strip && q.strip.length > 2)
                out.push(q.strip)
        }
        return out
    }
    // Where the track jumps from one run of squares to the next across a
    // gap in the print (13 to 14, 30 to 31, 43 to 44, 60 to 1), a piece of
    // road joins them over the gap; and at the corner from 17 to 18 the
    // black lead between their number strips is road too. Worked out from
    // the squares' outlines (with their strips), as rectangles.
    readonly property var roadJoins: {
        const data = boardView.squareData
        if (data.length < 60)
            return []
        function box(n) {
            const q = data[n - 1]
            const pts = q.polygon.concat(q.strip || [])
            const xs = pts.map(p => p.x), ys = pts.map(p => p.y)
            return { l: Math.min(...xs), r: Math.max(...xs), t: Math.min(...ys), b: Math.max(...ys) }
        }
        function rect(l, t, r, b) {
            return [Qt.point(l, t), Qt.point(r, t), Qt.point(r, b), Qt.point(l, b)]
        }
        const out = []
        // Across a gap: as wide as both, from the one's edge to the other's.
        for (const [m, n] of [[13, 14], [30, 31], [43, 44], [60, 1]]) {
            const a = box(m), b = box(n)
            const l = Math.max(a.l, b.l), r = Math.min(a.r, b.r)
            const t = Math.min(a.b, b.b), btm = Math.max(a.t, b.t)
            if (r > l && btm > t)
                out.push(rect(l, t, r, btm))
        }
        // The leads round the inner corners: right of 17, under 18, down to
        // 17's strip; right of 27, over 26, up to 27's strip.
        const a = box(17), b = box(18)
        if (b.r > a.r && a.b > b.b)
            out.push(rect(a.r, b.b, b.r, a.b))
        const c = box(27), d = box(26)
        if (d.r > c.r && d.t > c.t)
            out.push(rect(c.r, c.t, d.r, d.t))
        return out
    }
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
    signal deckActivated(string key)
    signal squareFocusRequested(int number)

    // The board point (board units) under view point (x, y): where the ray
    // from the camera through it meets the table, or null if it misses.
    // From the driver's seat, where it meets the road if it does, else the
    // board beside it.
    function boardPointAt(x, y) {
        const a = mapTo3DScene(Qt.vector3d(x, y, 0))
        const b = mapTo3DScene(Qt.vector3d(x, y, 100))
        const dy = b.y - a.y
        if (Math.abs(dy) < 1e-9)
            return null
        function at(level) {
            const t = (level - a.y) / dy
            // Above the horizon (from the driver's seat): the table is behind.
            if (t < 0)
                return null
            return Qt.point((a.x + (b.x - a.x) * t) / fillX, (a.z + (b.z - a.z) * t) / fillY)
        }
        if (road > 0) {
            const top = at(road)
            if (top && boardView.squareAtPoint(top.x, top.y) > 0)
                return top
        }
        return at(0)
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
            if (n > 0) {
                scene.squareActivated(n)
                return
            }
            // Or a card pile.
            const p = scene.boardPointAt(eventPoint.position.x, eventPoint.position.y)
            const deck = p ? boardView.deckAtPoint(p.x, p.y) : ""
            if (deck !== "")
                scene.deckActivated(deck)
        }
        onDoubleTapped: (eventPoint) => {
            const n = scene.squareAt(eventPoint.position.x, eventPoint.position.y)
            if (n > 0)
                scene.squareFocusRequested(n)
        }
    }

    environment: SceneEnvironment {
        backgroundMode: SceneEnvironment.Color
        // From the driver's seat: the room (RoomInterior), kept dim and
        // dimmer with distance, so the board stands out; nothing shows
        // beyond it.
        clearColor: scene.boardView.driverView ? scene.roomColor : Theme.table
        antialiasingMode: SceneEnvironment.MSAA
        antialiasingQuality: SceneEnvironment.High
        // What glossy pieces reflect (see Marker3D).
        lightProbe: scene.boardView.glossyPieces ? room : null
        fog: Fog {
            enabled: scene.boardView.driverView
            color: scene.roomColor
            depthEnabled: true
            depthNear: 1200
            depthFar: 9000
            depthCurve: 1.0
            density: 0.8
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
        position: rider ? Qt.vector3d(rider.centerX + Math.cos(rad) * ahead, scene.road + eyeHeight,
                                      rider.centerY + Math.sin(rad) * ahead)
                        : Qt.vector3d(500, scene.road + eyeHeight, 500)
        // The camera looks down -z; turned by y it looks along the heading.
        // A plane leans into its turns (BoardView.bank).
        eulerRotation: Qt.vector3d(-lookDown - scene.boardView.lookPitch, -heading - scene.boardView.lookYaw - 90,
                                   -scene.boardView.bank)
        fieldOfView: 55
        clipNear: 1
        // The room's far corner.
        clipFar: 16000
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
            alphaMode: PrincipledMaterial.Mask
            baseColorMap: Texture {
                id: detailTexture
                // No mipmaps: seen this flat, the GPU (with no anisotropic
                // filtering here) would take a coarser one, as blurred as
                // the board's own picture.
                generateMipmaps: false
                // Clamped: the rim, left clear, is all there is outside it
                // (on the road, whose tops reach beyond the patch).
                tilingModeHorizontal: Texture.ClampToEdge
                tilingModeVertical: Texture.ClampToEdge
                // Drawn as large as the picture: the 3D board draws an item
                // at its own size.
                sourceItem: Item {
                    width: detail.pixels
                    height: detail.pixels
                    Item {
                        anchors.fill: parent
                        anchors.margins: 2
                        clip: true
                    // The board's items only while riding.
                    Loader {
                        active: scene.boardView.driverView
                        transform: Scale { xScale: detail.pixels / detail.size; yScale: detail.pixels / detail.size }
                        x: (detail.size / 2 - detail.centreX) * detail.pixels / detail.size - 2
                        y: (detail.size / 2 - detail.centreY) * detail.pixels / detail.size - 2
                        sourceComponent: BoardSurface {
                            hoveredSquare: scene.hoveredSquare
                            route: scene.boardView.shownRoute
                            pointedSquare: scene.boardView.pointedSquare
                            ownerDiscs: false // bulbs stand there
                        }
                    }
                    }
                }
            }
        }
    }

    // From the driver's seat, the squares raised as a road (TrackGeometry):
    // their tops printed as on the board, with the sharper picture round
    // the piece over them, and the kerb down to the board.
    Model {
        visible: scene.road > 0
        geometry: TrackGeometry {
            outlines: scene.roadOutlines
            height: scene.road
            part: TrackGeometry.Top
        }
        materials: PrincipledMaterial {
            lighting: PrincipledMaterial.NoLighting
            cullMode: Material.NoCulling
            baseColorMap: boardTexture
        }
    }
    Model {
        visible: scene.road > 0
        y: 0.04
        geometry: TrackGeometry {
            outlines: scene.road > 0 ? scene.roadOutlines : []
            height: scene.road
            part: TrackGeometry.Top
            uvRect: Qt.rect(detail.centreX - detail.size / 2, detail.centreY - detail.size / 2, detail.size, detail.size)
        }
        materials: PrincipledMaterial {
            lighting: PrincipledMaterial.NoLighting
            alphaMode: PrincipledMaterial.Mask
            cullMode: Material.NoCulling
            baseColorMap: detailTexture
        }
    }
    // The joins, in the black of the print between the squares.
    Model {
        visible: scene.road > 0
        geometry: TrackGeometry {
            outlines: scene.road > 0 ? scene.roadJoins : []
            height: scene.road
            part: TrackGeometry.Top
        }
        materials: PrincipledMaterial {
            lighting: PrincipledMaterial.NoLighting
            cullMode: Material.NoCulling
            baseColor: Theme.boardBase
        }
    }
    Model {
        visible: scene.road > 0
        geometry: TrackGeometry {
            outlines: scene.road > 0 ? scene.roadOutlines.concat(scene.roadJoins) : []
            height: scene.road
            part: TrackGeometry.Sides
        }
        materials: PrincipledMaterial {
            baseColor: "#3a342e"
            roughness: 0.85
        }
    }

    // The room round the board, seen from the driver's seat: the table it
    // lies on, the floor far below, the walls, the window and the furniture.
    RoomInterior {
        visible: scene.boardView.driverView && scene.boardView.driverRoom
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
                id: boardTexture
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
                            pointedSquare: scene.boardView.pointedSquare
                            ownerDiscs: false // bulbs stand there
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
            position: Qt.vector3d(spot.x * scene.fillX, scene.road, spot.y * scene.fillY)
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
            // Where the track runs across the number strip (14 and 30), the
            // post stands beside the road instead, on the board.
            readonly property var moved: (GameController.boardExtras.signs || {})[modelData.number]
            spot: moved ? Qt.point(moved[0], moved[1]) : Qt.point(modelData.numberX, modelData.numberY)
            base: moved ? 0 : scene.road
            // The way the track comes in: from the square before.
            heading: scene.boardView.headingAt(modelData.number > 1 ? modelData.number - 1
                                                                    : scene.boardView.squareData.length)
        }
    }

    // The owner's disc in the corner of a square's print (BoardSquare)
    // stands up as a bulb: a ball glowing in the owner's colour on a stem,
    // on a dark plate a little wider than the ball, so that from above it is
    // the flat board's disc with its dark edge. Dark when mortgaged.
    Repeater3D {
        model: scene.boardView.squareData
        Node {
            id: bulb
            required property var modelData
            readonly property var ownerId: GameController.owners[modelData.number]
            readonly property var owner: ownerId !== undefined ? GameController.players[ownerId] : undefined
            readonly property bool mortgaged: GameController.mortgages[modelData.number] !== undefined
            readonly property color tint: owner ? owner.color : "transparent"
            // The light it gives: the owner's colour, dark ones (the blue car)
            // lifted a little; not so much that red turns pink.
            // A crimson (the red train) glows pure red: its own hue looks pink lit.
            readonly property bool crimson: tint.hslHue > 0.9
            readonly property color glow: Qt.hsla(crimson ? 0 : tint.hslHue, crimson ? Math.max(tint.hslSaturation, 0.9) : tint.hslSaturation,
                                                  Math.max(tint.hslLightness, 0.48), 1)
            // Where the disc is: the print's top right corner, turned with it.
            readonly property real disc: Math.max(9, Math.min(16, Math.min(modelData.labelWidth, modelData.labelHeight / (modelData.squash || 1)) * 0.24))
            readonly property real cx: modelData.labelWidth / 2 - 4 - disc / 2
            readonly property real cy: -modelData.labelHeight / 2 + (4 + disc / 2) * (modelData.squash || 1)
            readonly property real rad: modelData.labelRotation * Math.PI / 180
            visible: owner !== undefined
            // Stretched with the board when it fills the view (fillX, fillY).
            position: Qt.vector3d((modelData.labelX + cx * Math.cos(rad) - cy * Math.sin(rad)) * scene.fillX, scene.road,
                                  (modelData.labelY + cx * Math.sin(rad) + cy * Math.cos(rad)) * scene.fillY)
            // The ball's radius, the disc's less its edge.
            readonly property real ball: disc / 2 - 2
            Model {
                source: "#Cylinder" // 100 high, 50 in radius
                y: 0.5
                scale: Qt.vector3d(bulb.disc / 100, 0.01, bulb.disc / 100)
                materials: PrincipledMaterial { baseColor: Theme.ink; roughness: 0.6 }
            }
            Model {
                source: "#Cylinder"
                y: 3
                scale: Qt.vector3d(0.012, 0.06, 0.012)
                materials: PrincipledMaterial { baseColor: Theme.ink; roughness: 0.5; metalness: 0.6 }
            }
            Model {
                source: "#Sphere" // 50 in radius
                y: 6 + bulb.ball
                scale: Qt.vector3d(bulb.ball / 50, bulb.ball / 50, bulb.ball / 50)
                materials: PrincipledMaterial {
                    baseColor: bulb.mortgaged ? Qt.darker(bulb.tint, 2.5) : bulb.crimson ? bulb.glow : bulb.tint
                    roughness: 0.25
                    emissiveFactor: bulb.mortgaged ? Qt.vector3d(0, 0, 0)
                                                   : Qt.vector3d(bulb.glow.r * 0.75, bulb.glow.g * 0.75, bulb.glow.b * 0.75)
                }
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
            // Not the piece ridden in: seen from inside. A bankrupt
            // player's piece leaves the board.
            visible: known && !(scene.boardView.driverView && marker === scene.boardView.rider) && opacity > 0
            opacity: known && marker.bankrupt ? 0 : 1
            Behavior on opacity { NumberAnimation { duration: 600 } }
            position: known ? Qt.vector3d(marker.centerX * scene.fillX, scene.road, marker.centerY * scene.fillY)
                            : Qt.vector3d(0, 0, 0)
            scale: Qt.vector3d(0.5, 0.5, 0.5)

            // The ring round the piece whose turn it is, on the board: it
            // pulses a few times as the turn comes, then stands still.
            Model {
                readonly property bool active: piece.known && piece.marker.active
                onActiveChanged: if (active) ringPulse3D.restart()
                Component.onCompleted: if (active) ringPulse3D.restart()
                opacity: 0.9
                visible: active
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
                    id: ringPulse3D
                    running: false
                    loops: 3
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
