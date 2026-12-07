import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import Finans

// The board with a camera.
//
// Camera modes:
//   "overview" - the whole board, fitted to the window
//   "follow"   - zoomed in, tracking the active player's marker
//   "director" - automatic: overview between turns, follows markers while they
//                move, then eases back out
//   "free"     - pan (drag), zoom (wheel / pinch), double-click a square to
//                zoom to it; a minimap shows where you are
// "tilt" leans the board back like sitting at the table; combines with any mode.
Item {
    id: view
    clip: true
    // Render into a texture: keeps the perspective tilt from interfering with
    // the depth ordering of the rest of the scene and gives clean clipping.
    layer.enabled: true
    layer.samples: 4

    property string mode: "director"
    property bool tilt: false
    property real followZoomFactor: 2.4
    property real directorZoomFactor: 1.8

    // Tilted, the near edge of the board grows, so pull back a little.
    readonly property real fitZoom: Math.min(width, height) / 1060 * (tilt ? 0.8 : 1)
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

    readonly property rect visibleRect: Qt.rect(shownX - width / 2 / shownZoom, shownY - height / 2 / shownZoom,
                                                width / shownZoom, height / shownZoom)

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
        const bx = shownX + (px - width / 2) / shownZoom
        const by = shownY + (py - height / 2) / shownZoom
        const z = Math.max(fitZoom * 0.7, Math.min(fitZoom * 7, freeZoom * factor))
        freeZoom = z
        freeX = bx - (px - width / 2) / z
        freeY = by - (py - height / 2) / z
        shownX = freeX; shownY = freeY; shownZoom = freeZoom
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
            transformOrigin: Item.TopLeft
            scale: view.shownZoom
            x: view.width / 2 - view.shownX * view.shownZoom
            y: view.height / 2 - view.shownY * view.shownZoom

            // Board base with the blue rim of the original
            Rectangle {
                anchors.fill: parent
                anchors.margins: -14
                color: Theme.boardEdge
                radius: 6
                Rectangle { anchors.fill: parent; anchors.margins: 6; color: Theme.boardBase; radius: 3 }
            }

            // The bank's floor inside the number strip: a horseshoe open to
            // the right edge of the board, as on the original.
            Shape {
                ShapePath {
                    fillColor: "#c9d8e8"
                    strokeColor: "transparent"
                    PathPolyline { path: GameController.boardExtras.bankFloor }
                }
            }
            Text {
                readonly property var bank: GameController.boardExtras.bank
                x: bank.cx + 20 - width / 2
                y: bank.cy - height / 2
                text: "BANK"
                font.family: Theme.printFont
                font.pixelSize: 64
                font.bold: true
                font.letterSpacing: 4
                color: Theme.navy
            }

            // FINANS lettering
            Text {
                x: 440 - width / 2
                y: 450 - height / 2
                rotation: -90
                text: "FINANS"
                font.family: Theme.printFont
                font.pixelSize: 56
                font.bold: true
                font.letterSpacing: 6
                color: "#5f9e8a"
            }

            // Card piles
            Repeater {
                model: [
                    { key: "finanstidningen", color: Theme.tidningOrange, text: qsTr("FINANSTIDNINGEN") },
                    { key: "borstips", color: Theme.tipsPink, text: qsTr("BÖRSTIPS") }
                ]
                Rectangle {
                    required property var modelData
                    readonly property var r: GameController.boardExtras.decks[modelData.key]
                    x: r[0]; y: r[1]; width: r[2]; height: r[3]
                    color: modelData.color
                    border.color: Theme.ink
                    border.width: 1.5
                    radius: 3
                    Text {
                        anchors.centerIn: parent
                        width: parent.height - 10
                        rotation: -90
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WrapAnywhere
                        text: parent.modelData.text
                        font.pixelSize: 11
                        font.bold: true
                        color: Theme.ink
                    }
                }
            }
            Text {
                x: 20; y: 455; width: 240
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("A player must complete one lap before taking a card for the first time")
                font.pixelSize: 12
                color: Theme.paper
            }

            Repeater {
                id: squareRepeater
                model: view.squareData
                BoardSquare {
                    required property var modelData
                    sq: modelData
                    owner: GameController.owners[modelData.number] !== undefined ? GameController.owners[modelData.number] : -1
                    ownerColor: owner >= 0 && GameController.players[owner] ? GameController.players[owner].color : "transparent"
                    built: GameController.buildings[modelData.number] !== undefined
                    mortgaged: GameController.mortgages[modelData.number] !== undefined
                    pool: GameController.pools[modelData.number] || 0
                    highlighted: hovered || GameController.pendingSquare === modelData.number
                    onActivated: (n) => squareInfo.showSquare(n)
                    onFocusRequested: (n) => view.focusSquare(n)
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
            view.freeX = startX - translation.x / view.shownZoom
            view.freeY = startY - translation.y / view.shownZoom
            view.shownX = view.freeX
            view.shownY = view.freeY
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
