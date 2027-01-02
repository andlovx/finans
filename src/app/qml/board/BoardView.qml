// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import Finans

// The board with a camera: what both boards share. The camera, the pieces'
// walks (one PieceWalker per player) told in order with the cards, where
// pieces and buildings stand, the mouse, the minimap and the popups are
// here; the board itself is drawn by one of two: Board2D, flat items leaned
// back by a perspective rotation, which works without a 3D graphics API,
// or Board3D, one 3D scene seen by one camera.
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
//   "driver"   - the driver's seat: on the 3D board, looking out of the
//                front of the piece whose turn it is, or of the one that
//                walks (driverTarget), which walks evenly, without hops;
//                on the flat board as "follow"
// "tilt" leans the board back like sitting at the table; combines with any
// mode but "fill". On the 3D board it turns freely about every axis: round
// (boardRotation), leaning back (tiltDegrees) and rolled (boardRoll).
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
    // The whole board in 3D (Board3D), one scene seen by one camera; or the
    // flat board (Board2D) with pictures of the pieces, which is all there
    // is without a 3D graphics API.
    property bool board3DWanted: true
    readonly property bool board3D: board3DWanted && GraphicsInfo.api !== GraphicsInfo.Software
    // How far the tilted board leans back, in degrees: set by hand on the 3D
    // board (from flat to nearly edge on); the flat board's pictures of the
    // pieces are taken at 38.
    readonly property real defaultTilt: 38
    property real tiltDegrees: defaultTilt
    // How far the board leans back, in degrees (as it animates).
    readonly property real tiltWantedAngle: tilt ? (board3D ? tiltDegrees : defaultTilt) : 0
    property real tiltAngle: tiltWantedAngle
    Behavior on tiltAngle { enabled: !view.turning; NumberAnimation { duration: 500; easing.type: Easing.InOutQuad } }
    // How far the 3D board is rolled about the line of sight, in degrees
    // clockwise on the screen. Kept, but not shown, while the board does not
    // turn freely.
    property real boardRoll: 0
    readonly property real rollWanted: freeRotation ? boardRoll : 0
    property real shownRoll: rollWanted
    Behavior on shownRoll { enabled: !view.turning; NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }
    // How far the board is turned on the screen, in degrees clockwise: the
    // camera goes round it. Any angle on the 3D board; otherwise in
    // quarter turns (the flat board's pictures are taken from four sides),
    // to which it eases back when the board stops being one that turns
    // freely. Not kept within 0-360, so that it always turns the short way.
    property real boardRotation: 0
    readonly property bool freeRotation: board3D && !fill
    onFreeRotationChanged: if (!freeRotation) boardRotation = Math.round(boardRotation / 90) * 90
    // Turning by hand follows the pointer; other turns ease.
    property bool turning: false
    property real shownRotation: boardRotation
    Behavior on shownRotation { enabled: !view.turning; NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }
    // Turned a quarter or three: the board's x runs down the screen.
    readonly property bool sideways: Math.abs(Math.round(boardRotation / 90)) % 2 === 1
    function turnBy(quarters) {
        boardRotation = Math.round(boardRotation / 90) * 90 + quarters * 90
    }
    // Back to the board as printed: GO at the bottom right, not rolled,
    // and leaning back as far as it does at first.
    function turnBack() {
        boardRotation = Math.round(boardRotation / 360) * 360
        boardRoll = Math.round(boardRoll / 360) * 360
        tiltDegrees = defaultTilt
    }
    readonly property bool turnedAway: boardRotation % 360 !== 0 || rollWanted % 360 !== 0
                                       || (board3D && tilt && tiltDegrees !== defaultTilt)
    // The walkers (PieceWalker), one per player, which the board shown
    // draws the pieces at.
    // How much of the bottom edge something lies over (the status bar).
    property real bottomInset: 0
    readonly property int walkerCount: walkers.count
    function walkerAt(i) {
        return walkers.itemAt(i)
    }
    // The board shown (Board2D or Board3D).
    readonly property Item shownBoard: board3D ? board3DLoader.item : board2DLoader.item
    // Darkens the board while something is shown over it (a card, a
    // player's assets, the winner).
    property bool dimmed: false
    // A square pointed at elsewhere (a choice's option), marked on the board
    // and in the driver's strip.
    property int pointedSquare: 0
    readonly property bool fill: mode === "fill"
    // Riding in a piece, on the 3D board (Board3D's driver camera).
    readonly property bool driverView: mode === "driver" && board3D
    // The inside of the vehicle round the view (DriverCab).
    property bool driverCab: true
    // The room round the board (RoomInterior), seen from the driver's seat.
    property bool driverRoom: true
    // The room round the table, seen from the driver's seat.
    readonly property color roomColor: "#12161d"
    // The piece the driver's seat is in: driverTarget, which it moves to
    // through a short fade (seatChange).
    property Item rider: null
    // Which way the driver faces, degrees on the board (0 right, 90 down):
    // the rider's way, turned to smoothly.
    property real driverHeading: 0
    property bool turnSmoothly: false
    Behavior on driverHeading {
        enabled: view.turnSmoothly
        RotationAnimation { duration: 350; direction: RotationAnimation.Shortest; easing.type: Easing.OutQuad }
    }
    Connections {
        target: view.rider
        function onHeadingChanged() { view.driverHeading = view.rider.heading }
    }
    // How hard the driver steers, degrees: how far the way ahead still
    // turns from where the driver faces; eased. Right is positive.
    readonly property real steerNow: {
        if (!rider)
            return 0
        let d = (rider.heading - driverHeading) % 360
        if (d > 180) d -= 360
        if (d < -180) d += 360
        return d
    }
    property real steer: steerNow
    Behavior on steer { NumberAnimation { duration: 300; easing.type: Easing.OutQuad } }
    // 0 standing, 1 driving; eased (the cab's dials).
    property real drive: rider && rider.moving ? 1 : 0
    Behavior on drive { NumberAnimation { duration: 700; easing.type: Easing.InOutQuad } }
    // How far a plane leans into a turn, degrees, right wing down positive.
    readonly property real bank: rider && rider.kind === "plane" ? Math.max(-20, Math.min(20, steer * 0.5)) : 0

    // Into a piece: straight, facing its way.
    function seat(t) {
        turnSmoothly = false
        rider = t
        if (t)
            driverHeading = t.heading
        turnSmoothly = true
    }
    onDriverViewChanged: seat(driverView ? driverTarget : null)
    onDriverTargetChanged: {
        if (!driverView)
            return
        if (!rider || !driverTarget)
            seat(driverTarget)
        else if (driverTarget !== rider && !seatChange.running)
            seatChange.start()
    }
    // From one vehicle to another: a fade through the room's colour.
    SequentialAnimation {
        id: seatChange
        NumberAnimation { target: seatFade; property: "opacity"; to: 1; duration: 180; easing.type: Easing.InQuad }
        ScriptAction { script: view.seat(view.driverTarget) }
        NumberAnimation { target: seatFade; property: "opacity"; to: 0; duration: 260; easing.type: Easing.OutQuad }
    }
    // Where the driver looks, away from straight ahead, in degrees: right
    // (all the way round, -180 to 180) and down (nearly straight down or
    // up). Back to straight ahead when let go.
    property real lookYaw: 0
    property real lookPitch: 0
    property bool looking: false
    Behavior on lookYaw { enabled: !view.looking; NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }
    Behavior on lookPitch { enabled: !view.looking; NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }
    readonly property bool tilt: tiltWanted && !fill
    property real followZoomFactor: 2.4
    property real directorZoomFactor: 1.8

    // Tilted, the near edge of the board grows, so pull back a little.
    // Filling, the blue rim (14 units out from the squares, black for the
    // inner 8) is left just outside the view: only a thin black edge shows.
    // Turned part of a quarter, the board is wider across its corners.
    readonly property real fitZoom: {
        // Seen from straight above, a roll turns it as well.
        const r = (boardRotation + (tilt ? 0 : rollWanted)) * Math.PI / 180
        return Math.min(width, height) / (fill ? 1010 : 1060) * (tilt ? 0.8 : 1)
                / (Math.abs(Math.cos(r)) + Math.abs(Math.sin(r)))
    }
    // Filling, the board is stretched along the view's longer side; zoom
    // times these is the scale along the board's x and y (across and down,
    // unless it is turned sideways).
    readonly property real stretchAcross: fill && height > 0 ? Math.max(1, width / height) : 1
    readonly property real stretchDown: fill && width > 0 ? Math.max(1, height / width) : 1
    readonly property real fillX: sideways ? stretchDown : stretchAcross
    readonly property real fillY: sideways ? stretchAcross : stretchDown
    // The squares are laid out for the stretched board, 18-26 as deep as
    // the rows to the eye (GameController.boardStretch). In steps, once the
    // view has settled and no piece is walking: every square is made anew.
    readonly property real wantedStretch: Math.round(Math.max(1, fillX / fillY) * 50) / 50
    onWantedStretchChanged: stretchTimer.restart()
    onAnyMovingChanged: if (!anyMoving) stretchTimer.restart()
    Timer {
        id: stretchTimer
        interval: 150
        running: true
        onTriggered: if (!view.anyMoving) GameController.boardStretch = view.wantedStretch
    }
    property real shownFillX: fillX
    property real shownFillY: fillY
    Behavior on shownFillX { NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }
    Behavior on shownFillY { NumberAnimation { duration: 450; easing.type: Easing.InOutQuad } }
    readonly property real zoomX: shownZoom * shownFillX
    readonly property real zoomY: shownZoom * shownFillY
    readonly property var activeMarker: markerFor(GameController.currentPlayerId)
    readonly property bool anyMoving: {
        for (let i = 0; i < walkers.count; ++i) {
            const m = walkers.itemAt(i)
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

    readonly property bool following: mode === "follow" || mode === "driver"
                                      || (mode === "director" && (anyMoving || directorHold.running))
    readonly property var followTarget: mode === "director" && movingMarker ? movingMarker : activeMarker
    // The piece ridden in the driver's seat: the one that walks, until a
    // moment after it stops, else the one whose turn it is.
    readonly property var driverTarget: movingMarker && (anyMoving || directorHold.running) ? movingMarker : activeMarker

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

    // The part of the board in view (for the minimap, shown only on a board
    // turned in quarters).
    readonly property rect visibleRect: {
        const w = sideways ? height / zoomX : width / zoomX
        const h = sideways ? width / zoomY : height / zoomY
        return Qt.rect(shownX - w / 2, shownY - h / 2, w, h)
    }

    function markerFor(id) {
        for (let i = 0; i < walkers.count; ++i) {
            const m = walkers.itemAt(i)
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

    // About how far a piece reaches from its middle, along its length and
    // across it (from above, shadow included).
    function pieceSize(playerId) {
        const p = GameController.players[playerId]
        const kind = p && p.marker ? p.marker.split("_")[0] : "car"
        return kind === "boat" ? { along: 42, across: 10 }
             : kind === "plane" ? { along: 35, across: 23 }
             : { along: 26, across: 12 }
    }

    // What the pieces on plot `sq` (of squareData) keep clear of, or null
    // if no building stands on it: its middle (x, y), the way away from it
    // across the plot, away from the number strip (ux, uy), and how far
    // along that way from its middle its front is (`clear`, with a margin).
    function buildingKeepOff(sq) {
        if (!sq.building || GameController.buildings[sq.number] === undefined)
            return null
        const spot = buildingSpot(sq)
        const side = sq.stripSide || "bottom"
        const tx = side === "left" ? -1 : side === "right" ? 1 : 0
        const ty = side === "top" ? -1 : side === "bottom" ? 1 : 0
        const r = sq.labelRotation * Math.PI / 180
        // The models are about 46 wide and at most 41 deep, `size` wide on
        // the board, their depth this way.
        return { x: spot.x, y: spot.y,
                 ux: -(tx * Math.cos(r) - ty * Math.sin(r)),
                 uy: -(tx * Math.sin(r) + ty * Math.cos(r)),
                 clear: spot.size * 0.45 + 4 }
    }

    // Where a player's piece passes through square `squareNumber` on its
    // way: through the middle, or to one side of it when other pieces
    // stand there, keeping as far from them as the square allows.
    function passPoint(squareNumber, playerId) {
        const base = anchorFor(squareNumber, playerId, null)
        const sq = squareData[squareNumber - 1]
        if (!sq)
            return base
        const standing = []
        for (let i = 0; i < walkerCount; ++i) {
            const w = walkerAt(i)
            if (w && w.playerId !== playerId && !w.bankrupt && !w.moving
                    && w.shownSquare === squareNumber)
                standing.push(Qt.point(w.centerX, w.centerY))
        }
        if (standing.length === 0)
            return base
        const h = headingAt(squareNumber) * Math.PI / 180
        const cx = -Math.sin(h), cy = Math.cos(h)
        const d = Math.min(32, reach(sq, cx, cy) * 0.85 * 0.9)
        let best = base, bestGap = -1
        for (const f of [0, 1, -1, 0.5, -0.5]) {
            const q = Qt.point(base.x + cx * d * f, base.y + cy * d * f)
            let gap = Infinity
            for (const s of standing)
                gap = Math.min(gap, Math.hypot(q.x - s.x, q.y - s.y))
            if (gap > bestGap + 0.5) {
                best = q
                bestGap = gap
            }
        }
        return best
    }

    // Where a player's marker stands on a square. A piece alone stands in the
    // middle; pieces that share a square stand side by side across the track,
    // in order of player, in two rows when they are many or the square is
    // small. On a plot with a building they move away from it together,
    // just far enough. `at` maps player ids to the squares their pieces
    // are shown on (shownSquares; passed so that bindings follow it), or is
    // empty; the player counts as standing on the square.
    function anchorFor(squareNumber, playerId, at) {
        const sq = squareData[squareNumber - 1]
        if (!sq)
            return Qt.point(500, 500)
        // Bankrupt players' pieces have left the board.
        const here = []
        for (let i = 0; i < GameController.playerCount; ++i) {
            const gone = i !== playerId && GameController.players[i] && GameController.players[i].bankrupt === true
            if (!gone && (i === playerId || (at && at[i] === squareNumber)))
                here.push(i)
        }
        const k = here.length
        // Along the track, and across it.
        const h = headingAt(squareNumber) * Math.PI / 180
        const ax = Math.cos(h), ay = Math.sin(h)
        const cx = -ay, cy = ax
        // A piece is about 28 deep and 50 long (PieceWalker's size).
        const across = 2 * reach(sq, cx, cy) * 0.85
        const along = 2 * reach(sq, ax, ay) * 0.85
        const rows = k > 4 || across / k < 24 ? 2 : 1
        const perRow = Math.ceil(k / rows)
        function spotOf(slot) {
            if (k <= 1)
                return Qt.point(sq.anchorX, sq.anchorY)
            const row = Math.floor(slot / perRow)
            const inRow = rows === 2 && row === 1 ? k - perRow : perRow
            const col = slot % perRow
            const gap = Math.min(44, across / perRow)
            const a = rows === 2 ? (row - 0.5) * Math.min(52, along / 2) : 0
            const c = (col - (inRow - 1) / 2) * gap
            return Qt.point(sq.anchorX + ax * a + cx * c, sq.anchorY + ay * a + cy * c)
        }
        const slot = Math.max(0, here.indexOf(playerId))
        const p = spotOf(slot)
        const keepOff = buildingKeepOff(sq)
        if (!keepOff)
            return p
        // The pieces on the square move away from the building together,
        // as far as the one that needs it most must, as it faces: the
        // building stays where it is.
        const alongU = Math.abs(ax * keepOff.ux + ay * keepOff.uy)
        const acrossU = Math.abs(cx * keepOff.ux + cy * keepOff.uy)
        let shift = 0
        for (let i = 0; i < k; ++i) {
            const q = spotOf(i)
            const size = pieceSize(here[i])
            const need = keepOff.clear + alongU * size.along + acrossU * size.across
            const d = (q.x - keepOff.x) * keepOff.ux + (q.y - keepOff.y) * keepOff.uy
            shift = Math.max(shift, need - d)
        }
        return Qt.point(p.x + keepOff.ux * shift, p.y + keepOff.uy * shift)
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
        // As deep as it looks (BoardSquare's squash).
        const deep = sideways ? along : along / (sq.squash || 1)
        const across = sideways ? sq.labelHeight : sq.labelWidth
        const middle = ((sideways ? 0.53 : 0.43) + 1) / 2 - 0.5
        const r = sq.labelRotation * Math.PI / 180
        const lx = tx * along * middle
        const ly = ty * along * middle
        return { x: sq.labelX + lx * Math.cos(r) - ly * Math.sin(r),
                 y: sq.labelY + lx * Math.sin(r) + ly * Math.cos(r),
                 size: Math.max(14, Math.min(across * 0.55, deep * 0.5)) }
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

    // The card pile at board point (bx, by): "finanstidningen", "borstips"
    // or empty.
    function deckAtPoint(bx, by) {
        const decks = GameController.boardExtras.decks || {}
        for (const key in decks) {
            const r = decks[key]
            if (bx >= r[0] && bx <= r[0] + r[2] && by >= r[1] && by <= r[1] + r[3])
                return key
        }
        return ""
    }

    // The board point under view point (px, py), as the board shown has it
    // (on the 3D board where the ray from its camera meets the table), or
    // null.
    function boardPointAt(px, py) {
        return shownBoard ? shownBoard.boardPointAt(px, py) : null
    }

    function setMode(m) {
        if (m === "free" && mode !== "free") {
            freeX = shownX
            freeY = shownY
            freeZoom = shownZoom
        }
        mode = m
    }

    // The free camera as kept between sessions: its centre, and its zoom
    // over the fitted board, so that it suits another window size. Until
    // the zoom is changed it follows the fit, as the window settles.
    readonly property real freeZoomFactor: fitZoom > 0 ? freeZoom / fitZoom : 1
    function restoreFree(x, y, factor) {
        setMode("free")
        smooth = false
        freeX = x
        freeY = y
        freeZoom = Qt.binding(() => fitZoom * Math.max(0.7, Math.min(7, factor)))
        smooth = true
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
    // Steps: {kind: "dice", playerId, dice}, {kind: "move", playerId,
    // squares}, {kind: "card", deck, title, text, who, playerId} and
    // {kind: "sound", name}, heard as its
    // turn comes (Sounds). A card is shown by whoever listens to cardShown,
    // who calls stepDone() when it has been read.
    property var timeline: []
    property string telling: "" // the kind of step being told, or empty
    readonly property int waiting: timeline.length
    // Nothing left to show: choices and the next throw may follow.
    readonly property bool settled: timeline.length === 0 && telling === "" && !diceRolling && !anyMoving
    signal cardShown(string deck, string title, string text, string who, int playerId)
    // A bond draw: {kind, dice, numbers, prizes, winners, player (whose
    // turn it is)}; shown by whoever
    // listens, who calls stepDone("draw") when it has been seen.
    signal drawShown(var draw)
    // A gratuity on entering the bank: {player, dice, amount, bonus,
    // lowestDieOnly}; shown likewise, until stepDone("gratuity").
    signal gratuityShown(var gratuity)
    // What happened to a player: {player, kind, you, title, cause, intro,
    // lines, total}; shown likewise, until stepDone("notice").
    signal noticeShown(var notice)
    // A throw of the dice, rolled in the side panel when its turn comes:
    // after the dialogs before it have closed.
    signal diceShown(int playerId, var values)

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
    // The route ahead: the squares a piece walks over on its move, the last
    // the one it stops on, and whose move it is; the part still to walk
    // (as the walker goes), shown on the board from the driver's seat.
    property var route: []
    property int routePlayer: -1
    // Where the move began, and whether it walks along the track from
    // there (a throw) rather than jumps (a card or a square that sends the
    // piece elsewhere).
    property int routeFrom: 0
    readonly property bool routeWalks: route.length > 0 && route[0] === routeFrom % squareData.length + 1
    readonly property var routeWalker: routePlayer >= 0 ? markerFor(routePlayer) : null
    readonly property var routeAhead: routeWalker && route.length > 0
                                      ? route.slice(Math.max(0, route.length - routeWalker.stepsLeft)) : []
    readonly property var shownRoute: driverView ? routeAhead : []

    function nextStep() {
        while (telling === "" && timeline.length > 0) {
            const step = timeline[0]
            timeline = timeline.slice(1)
            if (step.kind === "sound") {
                Sounds.play(step.name)
                continue
            }
            // The dice roll (diceRolling) and hold the walk that follows.
            if (step.kind === "dice") {
                Sounds.play("dice")
                diceShown(step.playerId, step.dice)
                continue
            }
            if (step.kind === "card") {
                telling = "card"
                cardShown(step.deck, step.title, step.text, step.who, step.playerId)
                return
            }
            if (step.kind === "draw") {
                telling = "draw"
                drawShown(step.draw)
                return
            }
            if (step.kind === "gratuity") {
                telling = "gratuity"
                gratuityShown(step.gratuity)
                return
            }
            if (step.kind === "notice") {
                telling = "notice"
                noticeShown(step.notice)
                return
            }
            const m = markerFor(step.playerId)
            if (!m)
                continue
            telling = "move"
            movingMarker = m
            const last = step.squares.length - 1
            m.destination = step.squares[last]
            routeFrom = shownSquares[step.playerId] || 0
            route = step.squares
            routePlayer = step.playerId
            // On the way it passes through the middle of each square, or
            // round the pieces standing there; it lines up with the pieces
            // it joins on the last.
            m.walk(step.squares.map((n, i) => i === last ? anchorFor(n, step.playerId, shownSquares)
                                                         : passPoint(n, step.playerId)))
        }
    }
    // With nothing left to tell, every piece stands where the server says:
    // as the state comes into view, which waits for the board (the game
    // controller's inbox).
    function catchUp() {
        for (let i = 0; i < walkers.count; ++i) {
            const m = walkers.itemAt(i)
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
        function onBondDrawn(kind, dice, numbers, prizes, winners, inPrison) {
            view.tell({kind: "draw", draw: {kind: kind, dice: dice, numbers: numbers, prizes: prizes, winners: winners,
                                            inPrison: inPrison, player: GameController.currentPlayerId}})
        }
        function onGratuityPaid(playerId, dice, amount, bonus, lowestDieOnly) {
            view.tell({kind: "gratuity", gratuity: {player: playerId, dice: dice, amount: amount,
                                                    bonus: bonus, lowestDieOnly: lowestDieOnly}})
        }
        function onNoticeDue(playerId, kind, you, title, cause, intro, lines, total, cashLeft) {
            view.tell({kind: "notice", notice: {player: playerId, kind: kind, you: you, title: title, cause: cause,
                                                intro: intro, lines: lines, total: total, cashLeft: cashLeft}})
        }
        function onSoundCue(name) { view.tell({kind: "sound", name: name}) }
        function onDiceRolled(playerId, dice) { view.tell({kind: "dice", playerId: playerId, dice: dice}) }
        function onCardDrawn(playerId, deck, title, text) {
            const p = GameController.players[playerId]
            view.tell({kind: "card", deck: deck, title: title, text: text, who: p ? p.name : "", playerId: playerId})
        }
        function onStateChanged() {
            if (view.telling === "" && view.timeline.length === 0)
                view.catchUp()
        }
    }

    // Table surface
    Rectangle { anchors.fill: parent; color: Theme.table }

    // Where the pieces are and how they walk; the board shown draws them.
    Repeater {
        id: walkers
        model: GameController.playerCount
        PieceWalker {
            id: pw
            required property int index
            readonly property var p: GameController.players[index] || ({})
            playerId: index
            markerId: p.marker || ""
            active: GameController.currentPlayerId === index && GameController.inGame
            bankrupt: p.bankrupt === true
            held: view.diceRolling
            smoothWalk: view.driverView
            readonly property int modelPosition: p.position || 1
            // The square it is shown on (0 on the way), and its spot there
            // given who else is shown there.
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
                if (view.routePlayer === playerId) {
                    view.route = []
                    view.routePlayer = -1
                }
                directorHold.restart()
                view.showAt(playerId, destination)
                // After a glide across the board, line up with the track.
                heading = view.headingAt(destination)
                slideTo(spot)
                if (view.movingMarker === pw)
                    view.stepDone("move")
            }
            Component.onCompleted: placeAt(modelPosition)
        }
    }

    // The board, flat or in 3D; only one is made at a time.
    Loader {
        id: board2DLoader
        anchors.fill: parent
        active: !view.board3D
        sourceComponent: Board2D {
            boardView: view
            onSquareActivated: (n) => view.showDetails("square", n)
            onDeckActivated: (key) => view.showDetails("deck", key)
            onSquareFocusRequested: (n) => view.focusSquare(n)
        }
    }
    Loader {
        id: board3DLoader
        anchors.fill: parent
        active: view.board3D
        sourceComponent: Board3D {
            boardView: view
            onSquareActivated: (n) => view.showDetails("square", n)
            onDeckActivated: (key) => view.showDetails("deck", key)
            onSquareFocusRequested: (n) => view.focusSquare(n)
        }
    }

    // The driver's cab, over the 3D view.
    DriverCab {
        anchors.fill: parent
        visible: view.driverView && view.driverCab && view.rider !== null
        kind: view.rider ? view.rider.kind : "car"
        color: view.rider ? GameController.markerColor(view.rider.markerId) : "black"
        lookYaw: view.lookYaw
        lookPitch: view.lookPitch
        steer: view.steer
        drive: view.drive
        heading: view.driverHeading
        bank: view.bank
        // As Board3D's driver camera sees: 55 degrees from top to bottom.
        pixelsPerDegree: height / 55
    }

    // The square landed on, seen from the driver's seat.
    DriverSquareInfo {
        anchors.fill: parent
        visible: view.driverView
        rider: view.driverView ? view.rider : null
        // Below the road ahead.
        cardTop: driverStrip.visible ? driverStrip.y + driverStrip.height + 10 : 16
        onDetailsRequested: (square) => view.showDetails("square", square)
    }
    // The road ahead, at the top.
    DriverStrip {
        id: driverStrip
        anchors.horizontalCenter: parent.horizontalCenter
        y: 12
        visible: view.driverView && rider !== null
        rider: view.driverView ? view.rider : null
        // Walking along the track; a jump goes straight to where it lands.
        route: view.routeWalks && view.rider && view.routePlayer === view.rider.playerId ? view.routeAhead : []
        onSquareClicked: (square) => view.showDetails("square", square)
        pointed: view.pointedSquare
    }

    // The fade between vehicles (seatChange).
    Rectangle {
        id: seatFade
        anchors.fill: parent
        color: view.roomColor
        opacity: 0
        visible: opacity > 0
    }

    // ---- interaction (free camera)
    // Neither handler may take a drag away from an item that accepted the press
    // (a popup or button over the board); by default they would.
    DragHandler {
        id: drag
        target: null
        // With Ctrl, a drag turns the board (turnDrag). Not from the
        // driver's seat.
        acceptedModifiers: Qt.NoModifier
        enabled: !view.driverView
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
    // Looking round from the driver's seat: a drag turns the head, as the
    // mouse does in a game seen through someone's eyes, any way: round and
    // round, out of the back, down at the floor or up at the sky. Let go,
    // it turns back to straight ahead (the short way).
    DragHandler {
        target: null
        enabled: view.driverView
        grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
        property real startYaw: 0
        property real startPitch: 0
        onActiveChanged: {
            if (active) {
                startYaw = view.lookYaw
                startPitch = view.lookPitch
            }
            view.looking = active
            if (!active) {
                view.lookYaw = 0
                view.lookPitch = 0
            }
        }
        onTranslationChanged: {
            if (!active)
                return
            const yaw = startYaw + translation.x * 0.25
            view.lookYaw = yaw - 360 * Math.round(yaw / 360)
            // The camera already looks down by its lookDown (9 degrees);
            // short of straight down or up, where the view would spin.
            view.lookPitch = Math.max(-80, Math.min(80, startPitch + translation.y * 0.2))
        }
    }

    // Turning the 3D board by hand: a drag with the right button, or with
    // Ctrl and the left one. Sideways, like a turntable taken by its near
    // edge: dragging right turns it anticlockwise. Down leans it further
    // back (tilting it first if it lies flat), up towards straight above.
    // With Shift, sideways rolls it about the line of sight instead.
    component TurnDrag: DragHandler {
        target: null
        enabled: view.freeRotation && !view.driverView
        grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
        property bool rolls: false
        property real startRotation: 0
        property real startRoll: 0
        property real startTilt: 0
        onActiveChanged: {
            if (active) {
                startRotation = view.boardRotation
                startRoll = view.boardRoll
                startTilt = view.tilt ? view.tiltDegrees : 0
            }
            view.turning = active
        }
        onTranslationChanged: {
            if (!active)
                return
            if (rolls) {
                view.boardRoll = startRoll + translation.x * 0.3
                return
            }
            view.boardRotation = startRotation - translation.x * 0.3
            const lean = Math.max(0, Math.min(80, startTilt + translation.y * 0.25))
            if (lean !== startTilt || view.tilt) {
                view.tiltDegrees = lean
                view.tiltWanted = true
            }
        }
    }
    TurnDrag { acceptedButtons: Qt.RightButton; acceptedModifiers: Qt.NoModifier }
    TurnDrag { acceptedButtons: Qt.LeftButton; acceptedModifiers: Qt.ControlModifier }
    TurnDrag { acceptedButtons: Qt.RightButton; acceptedModifiers: Qt.ShiftModifier; rolls: true }
    TurnDrag { acceptedButtons: Qt.LeftButton; acceptedModifiers: Qt.ControlModifier | Qt.ShiftModifier; rolls: true }
    WheelHandler {
        enabled: !view.driverView
        // 8 % a notch (120).
        onWheel: (event) => view.zoomBy(Math.pow(1.08, event.angleDelta.y / 120), event.x, event.y)
    }
    PinchHandler {
        target: null
        enabled: !view.driverView
        grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
        property real startZoom: 1
        property real startRotation: 0
        onActiveChanged: {
            if (active) {
                view.setMode("free")
                startZoom = view.freeZoom
                startRotation = view.boardRotation
            }
            view.turning = active && view.freeRotation
        }
        onActiveScaleChanged: view.zoomBy(startZoom * activeScale / view.freeZoom, centroid.position.x, centroid.position.y)
        // Two fingers twisted turn the tilted 3D board.
        onActiveRotationChanged: if (active && view.freeRotation) view.boardRotation = startRotation + activeRotation
    }

    MiniMap {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        anchors.bottomMargin: 12 + view.bottomInset
        // The board shown's printed surface; on the 3D board, whose pieces
        // are not on it, the pieces as dots.
        boardItem: view.shownBoard ? view.shownBoard.surface : null
        sourceRect: view.shownBoard ? view.shownBoard.surfaceRect : Qt.rect(0, 0, 1000, 1000)
        pieces: {
            if (!view.board3D || !visible)
                return []
            const out = []
            for (let i = 0; i < view.walkerCount; ++i) {
                const m = view.walkerAt(i)
                if (m && m.markerId !== "" && !m.bankrupt && !(view.driverView && m === view.rider))
                    out.push({ x: m.centerX, y: m.centerY, color: GameController.markerColor(m.markerId) })
            }
            return out
        }
        viewport: view.visibleRect
        // From the driver's seat, always: where on the board the driver is.
        visible: view.driverView
                 || (!view.tilt && view.shownZoom > view.fitZoom * 1.3
                     && view.boardRotation % 90 === 0 && view.rollWanted % 90 === 0)
        showViewport: !view.driverView
        you: view.driverView && view.rider
             ? { x: view.rider.centerX, y: view.rider.centerY, heading: view.driverHeading,
                 color: GameController.markerColor(view.rider.markerId) }
             : null
        // Not from the driver's seat, which it would leave.
        onJumpTo: (bx, by) => { if (view.driverView) return; view.setMode("free"); view.freeX = bx; view.freeY = by }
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

    // Details of a square (clicked on the board), a share or a bond (clicked
    // in a player's assets or the bank), at the board's corner; one at a time.
    // kind: "square" (key: its number), "share" (a company or share id),
    // "bond" (a bond id) or "deck" ("finanstidningen" or "borstips").
    function showDetails(kind, key) {
        if (kind !== "square") squareInfo.close()
        if (kind !== "share") shareInfo.close()
        if (kind !== "bond") bondInfo.close()
        if (kind !== "deck") deckInfo.close()
        if (kind === "square") squareInfo.showSquare(key)
        else if (kind === "share") shareInfo.showShare(key)
        else if (kind === "bond") bondInfo.showBond(key)
        else if (kind === "deck") deckInfo.showDeck(key)
    }
    function closeDetails() {
        squareInfo.close()
        shareInfo.close()
        bondInfo.close()
        deckInfo.close()
    }
    SquareInfoPopup { id: squareInfo; parent: view }
    DeckInfoPopup { id: deckInfo; parent: view }
    ShareInfoPopup { id: shareInfo; parent: view }
    BondInfoPopup { id: bondInfo; parent: view }
}
