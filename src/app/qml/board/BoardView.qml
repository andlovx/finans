// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import Finans

// The board with a camera.
//
// Camera modes:
//   "overview" - the whole board, fitted to the window (the default)
//   "follow"   - zoomed in, tracking the active player's marker
//   "director" - automatic: overview between turns, follows markers while they
//                move, then eases back out
//   "free"     - pan (drag), zoom (wheel / pinch), double-click a square to
//                zoom to it; a minimap shows where you are
//   "fill"     - the whole board, its width and height stretched apart to
//                fill the view; no tilt
// "tilt" leans the board back like sitting at the table; combines with any
// mode but "fill".
Item {
    id: view
    clip: true
    // Render into a texture: keeps the perspective tilt from interfering with
    // the depth ordering of the rest of the scene and gives clean clipping.
    layer.enabled: true
    layer.samples: 4

    property string mode: "overview"
    property bool tiltWanted: false
    // Polished 3D pieces.
    property bool glossyPieces: false
    // The pieces in 3D, or as pictures of them.
    property bool pieces3D: true
    // Darkens the board while something is shown over it (a card, a
    // player's assets, the winner).
    property bool dimmed: false
    readonly property bool fill: mode === "fill"
    readonly property bool tilt: tiltWanted && !fill
    property real followZoomFactor: 2.4
    property real directorZoomFactor: 1.8

    // Tilted, the near edge of the board grows, so pull back a little.
    // Filling, the blue rim (14 units out from the squares, black for the
    // inner 8) is left just outside the view: only a thin black edge shows.
    readonly property real fitZoom: Math.min(width, height) / (fill ? 1010 : 1060) * (tilt ? 0.8 : 1)
    // Filling, the board is stretched along the view's longer side; zoom
    // times these is the scale across and down.
    readonly property real fillX: fill && height > 0 ? Math.max(1, width / height) : 1
    readonly property real fillY: fill && width > 0 ? Math.max(1, height / width) : 1
    property real shownFillX: fillX
    property real shownFillY: fillY
    Behavior on shownFillX { NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }
    Behavior on shownFillY { NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }
    readonly property real zoomX: shownZoom * shownFillX
    readonly property real zoomY: shownZoom * shownFillY
    readonly property var activeMarker: markerFor(GameController.currentPlayerId)
    readonly property bool anyMoving: {
        for (let i = 0; i < markers.count; ++i) {
            const m = markers.itemAt(i)
            if (m && m.moving)
                return true
        }
        return false
    }
    property var movingMarker: null
    // Markers wait for the dice to stop before they walk.
    property bool diceRolling: false

    // Director keeps following for a moment after a walk ends.
    Timer { id: directorHold; interval: 1400 }

    readonly property bool following: mode === "follow"
                                      || (mode === "director" && (anyMoving || directorHold.running))
    readonly property var followTarget: mode === "director" && movingMarker ? movingMarker : activeMarker

    // Free camera state (board units / zoom factor).
    property real freeX: 500
    property real freeY: 500
    property real freeZoom: fitZoom
    property bool smooth: true

    readonly property real camX: mode === "free" ? freeX
                               : following && followTarget ? followTarget.centerX : 500
    readonly property real camY: mode === "free" ? freeY
                               : following && followTarget ? followTarget.centerY : 500
    readonly property real camZoom: mode === "free" ? freeZoom
                                  : following ? fitZoom * (mode === "director" ? directorZoomFactor : followZoomFactor) : fitZoom

    property real shownX: camX
    property real shownY: camY
    property real shownZoom: camZoom
    Behavior on shownX { enabled: view.smooth; SmoothedAnimation { velocity: 1400 } }
    Behavior on shownY { enabled: view.smooth; SmoothedAnimation { velocity: 1400 } }
    Behavior on shownZoom { enabled: view.smooth; NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }

    readonly property rect visibleRect: Qt.rect(shownX - width / 2 / zoomX, shownY - height / 2 / zoomY,
                                                width / zoomX, height / zoomY)

    function markerFor(id) {
        for (let i = 0; i < markers.count; ++i) {
            const m = markers.itemAt(i)
            if (m && m.playerId === id)
                return m
        }
        return null
    }

    readonly property var squareData: GameController.squares

    // How far a square reaches from its anchor along the unit direction
    // (ux, uy), on the shorter side.
    function reach(sq, ux, uy) {
        let lo = 0, hi = 0
        for (const p of sq.polygon) {
            const d = (p.x - sq.anchorX) * ux + (p.y - sq.anchorY) * uy
            lo = Math.min(lo, d)
            hi = Math.max(hi, d)
        }
        return Math.min(-lo, hi)
    }

    // Where a player's marker stands on a square. A piece alone stands in the
    // middle; pieces that share a square stand side by side across the track,
    // in order of player, in two rows when they are many or the square is
    // small. `players` is GameController.players (passed so that bindings
    // follow it); the player counts as standing on the square.
    function anchorFor(squareNumber, playerId, players) {
        const sq = squareData[squareNumber - 1]
        if (!sq)
            return Qt.point(500, 500)
        const here = []
        for (let i = 0; i < (players || []).length; ++i) {
            if (i === playerId || (players[i] && players[i].position === squareNumber))
                here.push(i)
        }
        const k = here.length
        const slot = here.indexOf(playerId)
        if (k <= 1 || slot < 0)
            return Qt.point(sq.anchorX, sq.anchorY)
        // Along the track, and across it.
        const h = headingAt(squareNumber) * Math.PI / 180
        const ax = Math.cos(h), ay = Math.sin(h)
        const cx = -ay, cy = ax
        // A piece is about 28 deep and 50 long (PlayerMarker's size).
        const across = 2 * reach(sq, cx, cy) * 0.85
        const along = 2 * reach(sq, ax, ay) * 0.85
        const rows = k > 4 || across / k < 24 ? 2 : 1
        const perRow = Math.ceil(k / rows)
        const row = Math.floor(slot / perRow)
        const inRow = rows === 2 && row === 1 ? k - perRow : perRow
        const col = slot % perRow
        const gap = Math.min(44, across / perRow)
        const a = rows === 2 ? (row - 0.5) * Math.min(52, along / 2) : 0
        const c = (col - (inRow - 1) / 2) * gap
        return Qt.point(sq.anchorX + ax * a + cx * c, sq.anchorY + ay * a + cy * c)
    }

    // The way the track runs at a square (towards the next one), in degrees
    // on the board: 0 right, 90 down. A piece standing there faces that way.
    function headingAt(squareNumber) {
        const a = squareData[squareNumber - 1]
        const b = squareData[squareNumber % squareData.length]
        if (!a || !b)
            return 180
        return Math.atan2(b.anchorY - a.anchorY, b.anchorX - a.anchorX) * 180 / Math.PI
    }

    function setMode(m) {
        if (m === "free" && mode !== "free") {
            freeX = shownX
            freeY = shownY
            freeZoom = shownZoom
        }
        mode = m
    }

    function focusSquare(n) {
        const s = GameController.square(n)
        setMode("free")
        smooth = true
        freeX = s.anchorX
        freeY = s.anchorY
        freeZoom = fitZoom * 3.2
    }

    function zoomBy(factor, px, py) {
        setMode("free")
        smooth = false
        // keep the board point under the cursor fixed
        const bx = shownX + (px - width / 2) / zoomX
        const by = shownY + (py - height / 2) / zoomY
        const z = Math.max(fitZoom * 0.7, Math.min(fitZoom * 7, freeZoom * factor))
        freeZoom = z
        freeX = bx - (px - width / 2) / (z * shownFillX)
        freeY = by - (py - height / 2) / (z * shownFillY)
        smooth = true
    }

    Connections {
        target: GameController
        function onPlayerMoved(playerId, path, reason) {
            const m = view.markerFor(playerId)
            if (!m)
                return
            view.movingMarker = m
            // A throw walks square by square; a square, card or ticket that
            // sends the player elsewhere moves the marker there in one go.
            // On the way it passes through the middle of each square; it
            // lines up with the pieces it joins on the last.
            const squares = reason === "dice" ? path : path.slice(-1)
            const last = squares.length - 1
            m.walk(squares.map((n, i) => view.anchorFor(n, playerId, i === last ? GameController.players : [])))
        }
    }

    // Table surface
    Rectangle { anchors.fill: parent; color: Theme.table }

    Item {
        id: tiltLayer
        anchors.fill: parent
        transform: Rotation {
            id: tiltRotation
            origin.x: tiltLayer.width / 2
            origin.y: tiltLayer.height / 2
            axis { x: 1; y: 0; z: 0 }
            angle: view.tilt ? 38 : 0
            Behavior on angle { NumberAnimation { duration: 500; easing.type: Easing.InOutQuad } }
        }

        Item {
            id: board
            width: 1000
            height: 1000
            transform: Scale { xScale: view.zoomX; yScale: view.zoomY }
            x: view.width / 2 - view.shownX * view.zoomX
            y: view.height / 2 - view.shownY * view.zoomY

            // Board base with the blue rim of the original
            Rectangle {
                anchors.fill: parent
                anchors.margins: -14
                color: Theme.boardEdge
                radius: 6
                Rectangle { anchors.fill: parent; anchors.margins: 6; color: Theme.boardBase; radius: 3 }
            }

            // The middle of the board: the inner track's panel, the skyline,
            // FINANS round the bank, the card piles and the banking hall.
            BoardCentre { anchors.fill: parent }

            Repeater {
                id: squareRepeater
                model: view.squareData
                BoardSquare {
                    required property var modelData
                    sq: modelData
                    owner: GameController.owners[modelData.number] !== undefined ? GameController.owners[modelData.number] : -1
                    ownerColor: owner >= 0 && GameController.players[owner] ? GameController.players[owner].color : "transparent"
                    mortgaged: GameController.mortgages[modelData.number] !== undefined
                    pool: GameController.pools[modelData.number] || 0
                    highlighted: hovered || GameController.pendingSquare === modelData.number
                    onActivated: (n) => squareInfo.showSquare(n)
                    onFocusRequested: (n) => view.focusSquare(n)
                }
            }

            // A house, shop or factory stands on the plot: a mark at the corner
            // of the plot's label, reaching onto the next square. Drawn after
            // all squares so that no square covers it.
            Repeater {
                model: view.squareData
                Item {
                    id: built
                    required property var modelData
                    readonly property int owner: GameController.owners[modelData.number] !== undefined ? GameController.owners[modelData.number] : -1
                    visible: GameController.buildings[modelData.number] !== undefined
                    // The square's label box, in board units.
                    width: modelData.labelWidth
                    height: modelData.labelHeight
                    x: modelData.labelX - width / 2
                    y: modelData.labelY - height / 2
                    rotation: modelData.labelRotation
                    BuildingMark {
                        x: built.width - width * 0.55
                        y: -height * 0.45
                        size: Math.max(12, Math.min(built.width, built.height) * 0.38)
                        color: built.owner >= 0 && GameController.players[built.owner] ? GameController.players[built.owner].color : "transparent"
                    }
                }
            }

            Repeater {
                id: markers
                model: GameController.playerCount
                PlayerMarker {
                    id: pm
                    required property int index
                    readonly property var p: GameController.players[index] || ({})
                    playerId: index
                    // The pieces keep their shape on a stretched board.
                    transform: Scale {
                        origin.x: pm.width / 2
                        origin.y: pm.height / 2
                        xScale: 1 / view.shownFillX
                        yScale: 1 / view.shownFillY
                    }
                    markerId: p.marker || ""
                    active: GameController.currentPlayerId === index && GameController.inGame
                    bankrupt: p.bankrupt === true
                    held: view.diceRolling
                    tiltAngle: tiltRotation.angle
                    glossy: view.glossyPieces
                    pictures: !view.pieces3D
                    detail: view.shownZoom * Screen.devicePixelRatio
                    readonly property int modelPosition: p.position || 1
                    // Its spot on its square, given who else stands there.
                    readonly property point spot: view.anchorFor(modelPosition, playerId, GameController.players)
                    function placeAt(n) {
                        place(spot)
                        heading = view.headingAt(n)
                    }
                    onModelPositionChanged: if (!moving) placeAt(modelPosition)
                    // Make room, or close up, when another piece comes or goes.
                    onSpotChanged: if (!moving) slideTo(spot)
                    onWalkFinished: {
                        directorHold.restart()
                        // After a glide across the board, line up with the track.
                        heading = view.headingAt(modelPosition)
                        // The square may have filled up meanwhile.
                        slideTo(spot)
                    }
                    Component.onCompleted: placeAt(modelPosition)
                }
            }
        }
    }

    // ---- interaction (free camera)
    // Neither handler may take a drag away from an item that accepted the press
    // (a popup or button over the board); by default they would.
    DragHandler {
        id: drag
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
        property real startX
        property real startY
        onActiveChanged: {
            if (active) {
                view.setMode("free")
                startX = view.freeX
                startY = view.freeY
                view.smooth = false
            } else {
                view.smooth = true
            }
        }
        onTranslationChanged: {
            if (!active)
                return
            view.freeX = startX - translation.x / view.zoomX
            view.freeY = startY - translation.y / view.zoomY
        }
    }
    WheelHandler {
        onWheel: (event) => view.zoomBy(Math.pow(1.0015, event.angleDelta.y), event.x, event.y)
    }
    PinchHandler {
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
        property real startZoom: 1
        onActiveChanged: if (active) { view.setMode("free"); startZoom = view.freeZoom }
        onActiveScaleChanged: view.zoomBy(startZoom * activeScale / view.freeZoom, centroid.position.x, centroid.position.y)
    }

    MiniMap {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        boardItem: board
        viewport: view.visibleRect
        visible: !view.tilt && view.shownZoom > view.fitZoom * 1.3
        onJumpTo: (bx, by) => { view.setMode("free"); view.freeX = bx; view.freeY = by }
    }

    // The board in the shade while something is shown over it. It takes no
    // input, so the board can still be moved and clicked.
    // Not while a shade over the whole window darkens it already.
    Shade {
        anchors.fill: parent
        overWindow: false
        opacity: view.dimmed && Shades.overWindow === 0 ? 1 : 0
        visible: opacity > 0
    }

    // Square details on click
    SquareInfoPopup { id: squareInfo; parent: view } // at the board's corner
}
