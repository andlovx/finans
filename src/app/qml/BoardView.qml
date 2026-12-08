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

    // Where a player's marker stands on a square; players share a square
    // without covering each other.
    function anchorFor(squareNumber, playerId) {
        const sq = squareData[squareNumber - 1]
        if (!sq)
            return Qt.point(500, 500)
        const offsets = [[-13, -9], [13, -9], [-13, 9], [13, 9], [0, -20], [0, 20]]
        const o = offsets[playerId % offsets.length]
        return Qt.point(sq.anchorX + o[0], sq.anchorY + o[1])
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
            const pts = path.map(n => view.anchorFor(n, playerId))
            m.walk(pts)
        }
    }

    // Table surface
    Rectangle { anchors.fill: parent; color: Theme.table }

    Item {
        id: tiltLayer
        anchors.fill: parent
        transform: Rotation {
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

            // The middle of the board, as on the original: the inner track's
            // black panel framed in blue, the evening sky with the city's
            // skyline, FINANS round the bank, and the banking hall.
            Rectangle {
                x: 0; y: 144; width: 410; height: 686
                color: "#5d80ae"
            }
            // The panel's edge is as close to 14–17 and 18–26 as to 27–30.
            Rectangle {
                x: 0; y: 158; width: 380; height: 636
                radius: 12
                color: Theme.boardBase
                // Square on the left, where the panel meets the board's edge.
                Rectangle { width: 20; height: parent.height; color: parent.color }
            }
            Skyline {
                // Upright it is 686 long and 143 high; turned, the ground faces the bank.
                width: 686
                height: 143
                blueEnd: 0.12
                x: 463.5 - width / 2
                y: 487 - height / 2
                rotation: -90
            }

            // FINANS, twice, round the outside of the fan
            Repeater {
                model: {
                    const bank = GameController.boardExtras.bank
                    const out = []
                    for (const from of [206, 124]) {
                        for (let i = 0; i < 6; ++i) {
                            const a = from + i * 5.9
                            const r = 372
                            out.push({ letter: "FINANS"[i], angle: a,
                                       x: bank.cx + r * Math.cos(a * Math.PI / 180), y: bank.cy + r * Math.sin(a * Math.PI / 180) })
                        }
                    }
                    return out
                }
                Text {
                    required property var modelData
                    x: modelData.x - width / 2
                    y: modelData.y - height / 2
                    rotation: modelData.angle + 90 // the top of the letters away from the bank
                    text: modelData.letter
                    font.family: Theme.printFont
                    font.pixelSize: 54
                    font.bold: true
                    color: "#5e9a7d"
                }
            }

            // Card piles, with their names on a label strip, and the rule
            // for taking cards in a framed box.
            Repeater {
                model: [
                    { key: "finanstidningen", color: Theme.tidningOrange, text: qsTr("FINANSTIDNINGEN") },
                    { key: "borstips", color: Theme.tipsPink, text: qsTr("BÖRSTIPS") }
                ]
                Rectangle {
                    id: pile
                    required property var modelData
                    readonly property var r: GameController.boardExtras.decks[modelData.key]
                    x: r[0]; y: r[1]; width: r[2]; height: r[3]
                    color: modelData.color
                    border.color: Theme.ink
                    border.width: 1
                    Rectangle {
                        width: parent.width * 0.14
                        height: parent.height
                        color: Theme.cream
                        border.color: Theme.ink
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            rotation: -90
                            text: pile.modelData.text
                            font.family: Theme.printFont
                            font.pixelSize: Math.min(parent.width * 0.6, pile.height * 0.9 / Math.max(1, text.length) * 1.7)
                            font.bold: true
                            color: Theme.ink
                        }
                    }
                }
            }
            Rectangle {
                readonly property var r: GameController.boardExtras.note
                x: r[0]; y: r[1]; width: r[2]; height: r[3]
                color: "transparent"
                border.color: Theme.stripYellow
                border.width: 2
                Text {
                    anchors.centerIn: parent
                    width: parent.height - 16
                    height: parent.width - 8
                    rotation: -90
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    fontSizeMode: Text.Fit
                    text: qsTr("A player must complete one lap before taking a card for the first time")
                    font.family: Theme.printFont
                    font.weight: Font.DemiBold
                    font.pixelSize: 15
                    color: Theme.cream
                }
            }

            // The banking hall inside the horseshoe: upright it is 392 wide
            // and 334 high, and it faces a player at the right edge.
            BankHall {
                readonly property var bank: GameController.boardExtras.bank
                width: 2 * bank.r
                height: 1000 - (bank.cx - bank.r)
                x: (bank.cx - bank.r + 1000) / 2 - width / 2
                y: bank.cy - height / 2
                rotation: -90
            }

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
                    Shape {
                        id: mark
                        readonly property real u: Math.max(12, Math.min(built.width, built.height) * 0.38)
                        width: u
                        height: u
                        x: built.width - u * 0.55
                        y: -u * 0.45
                        ShapePath {
                            fillColor: built.owner >= 0 && GameController.players[built.owner] ? GameController.players[built.owner].color : "transparent"
                            strokeColor: Theme.paper
                            strokeWidth: 1.5
                            joinStyle: ShapePath.MiterJoin
                            PathPolyline {
                                readonly property real u: mark.u
                                path: [Qt.point(0, u * 0.45), Qt.point(u * 0.5, 0), Qt.point(u, u * 0.45), Qt.point(u * 0.85, u * 0.45),
                                       Qt.point(u * 0.85, u), Qt.point(u * 0.15, u), Qt.point(u * 0.15, u * 0.45), Qt.point(0, u * 0.45)]
                            }
                        }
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
                    readonly property int modelPosition: p.position || 1
                    onModelPositionChanged: if (!moving) place(view.anchorFor(modelPosition, playerId))
                    onWalkFinished: directorHold.restart()
                    Component.onCompleted: place(view.anchorFor(modelPosition, playerId))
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

    // Square details on click
    Popup {
        id: squareInfo
        property var sq: ({})
        function showSquare(n) {
            sq = GameController.square(n)
            open()
        }
        x: 16
        y: view.height - height - 16
        width: 300
        padding: 14
        background: Rectangle { color: Theme.paper; radius: 6; border.color: Theme.ink }
        contentItem: Column {
            spacing: 4
            Text { text: qsTr("Square %1").arg(squareInfo.sq.number); font.bold: true; color: "#6b5b47" }
            Text { text: squareInfo.sq.name || ""; font.pixelSize: 20; font.bold: true; wrapMode: Text.WordWrap; width: 270; color: Theme.ink }
            Text { visible: (squareInfo.sq.note || "").length > 0; text: squareInfo.sq.note || ""; wrapMode: Text.WordWrap; width: 270; color: Theme.ink }
            Text { visible: squareInfo.sq.price > 0; text: qsTr("Price: %1").arg(GameController.formatMoney(squareInfo.sq.price || 0)); color: Theme.ink }
            Text {
                readonly property var owner: GameController.owners[squareInfo.sq.number]
                visible: owner !== undefined
                text: owner !== undefined && GameController.players[owner] ? qsTr("Owner: %1").arg(GameController.players[owner].name) : ""
                color: Theme.ink
            }
            Text { visible: squareInfo.sq.verified === false; text: qsTr("(Rule text not yet verified)"); font.italic: true; color: "#a04030" }
        }
    }
}
