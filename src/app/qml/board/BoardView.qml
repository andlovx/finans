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
    // The whole board in 3D, one scene seen by one camera (Board3D), where
    // the board can draw in 3D. A preview: the flat board is the default.
    property bool board3DWanted: false
    readonly property bool board3D: board3DWanted && GraphicsInfo.api !== GraphicsInfo.Software
    // How far the board leans back, in degrees (as it animates).
    readonly property real tiltAngle: tiltRotation.angle
    readonly property int markerCount: markers.count
    function markerAt(i) {
        return markers.itemAt(i)
    }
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
    // small. `at` maps player ids to the squares their pieces are shown on
    // (shownSquares; passed so that bindings follow it), or is empty; the
    // player counts as standing on the square.
    function anchorFor(squareNumber, playerId, at) {
        const sq = squareData[squareNumber - 1]
        if (!sq)
            return Qt.point(500, 500)
        const here = []
        for (let i = 0; i < GameController.playerCount; ++i) {
            if (i === playerId || (at && at[i] === squareNumber))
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

    // Where a building stands on plot `sq` (a square of squareData), and its
    // width there: on the drawing of the buildings, the part of the label
    // next to the number strip, from 43 % (53 % sideways) of the way to it
    // (see PlotFace); in the middle of the drawing, turned with the label.
    function buildingSpot(sq) {
        const side = sq.stripSide || "bottom"
        const sideways = side === "left" || side === "right"
        const tx = side === "left" ? -1 : side === "right" ? 1 : 0
        const ty = side === "top" ? -1 : side === "bottom" || !side ? 1 : 0
        const along = sideways ? sq.labelWidth : sq.labelHeight
        const across = sideways ? sq.labelHeight : sq.labelWidth
        const middle = ((sideways ? 0.53 : 0.43) + 1) / 2 - 0.5
        const r = sq.labelRotation * Math.PI / 180
        const lx = tx * along * middle
        const ly = ty * along * middle
        return { x: sq.labelX + lx * Math.cos(r) - ly * Math.sin(r),
                 y: sq.labelY + lx * Math.sin(r) + ly * Math.cos(r),
                 size: Math.max(14, Math.min(across * 0.55, along * 0.5)) }
    }

    // The tilted board's perspective leans and squashes what stands on it,
    // the more so the further it is from the middle of the view. A piece or
    // building standing at board point (bx, by), its base at (cx, cy) in its
    // own item, stands upright on the screen, at the board's scale across,
    // with this matrix as its transform: it undoes the perspective's local
    // effect there, measured by mapping two nearby points.
    function upright(bx, by, cx, cy) {
        // The mapping depends on these (read here so that bindings follow).
        const angle = tiltRotation.angle
        const camera = [view.shownX, view.shownY, view.zoomX, view.zoomY, view.width, view.height]
        if (angle === 0)
            return Qt.matrix4x4()
        const p = board.mapToItem(view, bx, by)
        const px = board.mapToItem(view, bx + 1, by)
        const py = board.mapToItem(view, bx, by + 1)
        const a = px.x - p.x, c = px.y - p.y, b = py.x - p.x, d = py.y - p.y
        const det = a * d - b * c
        if (Math.abs(det) < 1e-9)
            return Qt.matrix4x4()
        const k = Math.hypot(a, c) / det
        const m00 = k * d, m01 = -k * b, m10 = -k * c, m11 = k * a
        return Qt.matrix4x4(m00, m01, 0, cx - m00 * cx - m01 * cy,
                            m10, m11, 0, cy - m10 * cx - m11 * cy,
                            0, 0, 1, 0,
                            0, 0, 0, 1)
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

    // The square at board point (bx, by), its strip included, or 0.
    function squareAtPoint(bx, by) {
        function inside(poly) {
            let c = false
            for (let i = 0, j = poly.length - 1; i < poly.length; j = i++) {
                const a = poly[i], b = poly[j]
                if ((a.y > by) !== (b.y > by) && bx < (b.x - a.x) * (by - a.y) / (b.y - a.y) + a.x)
                    c = !c
            }
            return c
        }
        for (const sq of squareData) {
            if (inside(sq.polygon) || (sq.strip && sq.strip.length > 2 && inside(sq.strip)))
                return sq.number
        }
        return 0
    }

    // The board point under view point (px, py): on the 3D board where the
    // ray from its camera meets the table; on the flat one by the zoom.
    function boardPointAt(px, py) {
        if (board3DLoader.item)
            return board3DLoader.item.boardPointAt(px, py)
        return Qt.point(shownX + (px - width / 2) / zoomX, shownY + (py - height / 2) / zoomY)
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
        const before = boardPointAt(px, py)
        freeZoom = Math.max(fitZoom * 0.7, Math.min(fitZoom * 7, freeZoom * factor))
        const after = boardPointAt(px, py)
        if (before && after) {
            freeX += before.x - after.x
            freeY += before.y - after.y
        }
        smooth = true
    }

    // The squares the pieces are shown on (player id -> square), 0 while a
    // piece is on its way. The server's positions run ahead of the board:
    // a piece makes room for another only when that one arrives.
    property var shownSquares: ({})
    function showAt(playerId, square) {
        const s = Object.assign({}, shownSquares)
        s[playerId] = square
        shownSquares = s
    }

    // What happens on the board is told in order, one step at a time: the
    // dice, the walk, then a card drawn there, then a move the card makes.
    // Steps: {kind: "move", playerId, squares} and {kind: "card", deck,
    // title, text, who}. A card is shown by whoever listens to cardShown,
    // who calls stepDone() when it has been read.
    property var timeline: []
    property string telling: "" // the kind of step being told, or empty
    readonly property int waiting: timeline.length
    // Nothing left to show: choices and the next throw may follow.
    readonly property bool settled: timeline.length === 0 && telling === "" && !diceRolling && !anyMoving
    signal cardShown(string deck, string title, string text, string who)

    function tell(step) {
        timeline = timeline.concat([step])
        nextStep()
    }
    function stepDone(kind) {
        if (telling !== kind)
            return
        telling = ""
        nextStep()
    }
    function nextStep() {
        while (telling === "" && timeline.length > 0) {
            const step = timeline[0]
            timeline = timeline.slice(1)
            if (step.kind === "card") {
                telling = "card"
                cardShown(step.deck, step.title, step.text, step.who)
                return
            }
            const m = markerFor(step.playerId)
            if (!m)
                continue
            telling = "move"
            movingMarker = m
            const last = step.squares.length - 1
            m.destination = step.squares[last]
            // On the way it passes through the middle of each square; it
            // lines up with the pieces it joins on the last.
            m.walk(step.squares.map((n, i) => anchorFor(n, step.playerId, i === last ? shownSquares : null)))
        }
        if (telling === "")
            catchUp()
    }
    // With nothing left to tell, every piece stands where the server says.
    function catchUp() {
        for (let i = 0; i < markers.count; ++i) {
            const m = markers.itemAt(i)
            if (m && !m.moving && shownSquares[m.playerId] !== m.modelPosition)
                m.placeAt(m.modelPosition)
        }
    }

    Connections {
        target: GameController
        function onPlayerMoved(playerId, path, reason) {
            // A throw walks square by square; a square, card or ticket that
            // sends the player elsewhere moves the marker there in one go.
            view.tell({kind: "move", playerId: playerId, squares: reason === "dice" ? path : path.slice(-1)})
        }
        function onCardDrawn(playerId, deck, title, text) {
            const p = GameController.players[playerId]
            view.tell({kind: "card", deck: deck, title: title, text: text, who: p ? p.name : ""})
        }
        function onStateChanged() {
            if (view.telling === "" && view.timeline.length === 0)
                view.catchUp()
        }
    }

    // Table surface
    Rectangle { anchors.fill: parent; color: Theme.table }

    Item {
        id: tiltLayer
        anchors.fill: parent
        // Hidden under the 3D board. Its pieces still walk: the 3D board
        // shows them where they are.
        visible: !view.board3D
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

            BoardSurface {
                onSquareActivated: (n) => squareInfo.showSquare(n)
                onSquareFocusRequested: (n) => view.focusSquare(n)
            }

            // A house, shop or factory stands on the plot, in 3D, on the
            // drawing of the buildings next to the
            // number strip (see PlotFace). Drawn after all squares so that no
            // square covers it, and before the pieces, which pass over it.
            Repeater {
                model: view.squareData
                BuildingPiece {
                    id: built
                    required property var modelData
                    visible: GameController.buildings[modelData.number] !== undefined && !!modelData.building
                    readonly property var spot: view.buildingSpot(modelData)
                    readonly property real size: spot.size
                    // Its base: so that the building covers the middle of the
                    // drawing. Seen from the side on the tilted board it rises
                    // up the screen from its base, so the base is lower.
                    readonly property point base: Qt.point(spot.x, spot.y + 10.5 * Math.cos(elevation * Math.PI / 180) * scale)
                    kind: modelData.building || "house"
                    heading: modelData.labelRotation
                    tiltAngle: view.tiltAngle
                    glossy: view.glossyPieces
                    pictures: !view.pieces3D
                    detail: view.shownZoom * Screen.devicePixelRatio
                    x: base.x - width / 2
                    y: base.y - height / 2
                    // The house model is about 46 units wide, 23 pixels at
                    // its natural size.
                    scale: size / 23
                    // They keep their shape on a stretched board, as the
                    // pieces do, and stand upright on the tilted one.
                    transform: [
                        Scale {
                            origin.x: built.width / 2
                            origin.y: built.height / 2
                            xScale: 1 / view.shownFillX
                            yScale: 1 / view.shownFillY
                        },
                        Matrix4x4 { matrix: view.upright(built.base.x, built.base.y, built.width / 2, built.height / 2) }
                    ]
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
                    upright: view.upright(centerX, centerY, width / 2, height / 2)
                    glossy: view.glossyPieces
                    pictures: !view.pieces3D
                    detail: view.shownZoom * Screen.devicePixelRatio
                    readonly property int modelPosition: p.position || 1
                    // The square it is shown on (0 on the way), and its spot
                    // there given who else is shown there.
                    readonly property int shownSquare: view.shownSquares[playerId] !== undefined
                                                       ? view.shownSquares[playerId] : modelPosition
                    readonly property point spot: shownSquare > 0 ? view.anchorFor(shownSquare, playerId, view.shownSquares)
                                                                  : Qt.point(0, 0)
                    // Where the walk being told ends.
                    property int destination: 0
                    function placeAt(n) {
                        view.showAt(playerId, n)
                        place(spot)
                        heading = view.headingAt(n)
                    }
                    // Make room, or close up, when another piece comes or goes.
                    onSpotChanged: if (!moving && shownSquare > 0) slideTo(spot)
                    onDeparted: view.showAt(playerId, 0)
                    onWalkFinished: {
                        directorHold.restart()
                        view.showAt(playerId, destination)
                        // After a glide across the board, line up with the track.
                        heading = view.headingAt(destination)
                        slideTo(spot)
                        if (view.movingMarker === pm)
                            view.stepDone("move")
                    }
                    Component.onCompleted: placeAt(modelPosition)
                }
            }
        }
    }

    Loader {
        id: board3DLoader
        anchors.fill: parent
        active: view.board3D
        sourceComponent: Board3D {
            boardView: view
            onSquareActivated: (n) => squareInfo.showSquare(n)
            onSquareFocusRequested: (n) => view.focusSquare(n)
        }
    }


    // ---- interaction (free camera)
    // Neither handler may take a drag away from an item that accepted the press
    // (a popup or button over the board); by default they would.
    DragHandler {
        id: drag
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
        // The board point first under the pointer, which stays under it.
        property point grabbed
        onActiveChanged: {
            if (active) {
                view.setMode("free")
                view.smooth = false
                grabbed = view.boardPointAt(centroid.pressPosition.x, centroid.pressPosition.y) || Qt.point(view.freeX, view.freeY)
            } else {
                view.smooth = true
            }
        }
        onTranslationChanged: {
            if (!active)
                return
            const now = view.boardPointAt(centroid.position.x, centroid.position.y)
            if (!now)
                return
            view.freeX += grabbed.x - now.x
            view.freeY += grabbed.y - now.y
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
        // On the 3D board the flat one is hidden: its printed surface, and
        // the pieces as dots.
        boardItem: board3DLoader.item ? board3DLoader.item.surface : board
        sourceRect: board3DLoader.item ? Qt.rect(14, 14, 1000, 1000) : Qt.rect(0, 0, 1000, 1000)
        pieces: {
            if (!board3DLoader.item || !visible)
                return []
            const out = []
            for (let i = 0; i < view.markerCount; ++i) {
                const m = view.markerAt(i)
                if (m && m.markerId !== "" && !m.bankrupt)
                    out.push({ x: m.centerX, y: m.centerY, color: GameController.markerColor(m.markerId) })
            }
            return out
        }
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
