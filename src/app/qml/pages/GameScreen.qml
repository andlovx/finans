// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Page {
    id: screen
    background: Rectangle { color: Theme.table }

    // The view mode, tilt and free camera last chosen, kept for the next start. Not for
    // screenshot runs: those always start from the defaults.
    readonly property bool remember: !Qt.application.arguments.some(a => a.startsWith("--screenshot"))
    Settings {
        id: viewSettings
        category: "view"
        // On a phone the board fills the screen and the status bar is
        // hidden: there is no room to spare.
        property string mode: Theme.phone ? "fill" : "overview"
        property bool tilt: false
        // The narrow side panel on a phone, leaving the board the room.
        property bool compactPanel: Theme.phone
        property bool dockedPanel: true
        property bool glossyPieces: false
        // The flat board chosen over the 3D one. (Not "board3D", which the
        // preview of the 3D board kept, off by default.)
        property bool flatBoard: false
        property bool driverCab: true
        property bool driverRoom: true
        property bool statusBar: !Theme.phone
        // How far the board is turned (BoardView.boardRotation), 0-360,
        // rolled (boardRoll) and, tilted, leans back (tiltDegrees).
        property real rotation: 0
        property real roll: 0
        property real tiltAngle: 38
        // The free camera (mode "free"): its centre in board units, and its
        // zoom over the fitted board (BoardView.freeZoomFactor).
        property real freeX: 500
        property real freeY: 500
        property real freeZoom: 1
    }
    // Gone, it holds back nothing the server sends.
    Component.onDestruction: GameController.setBoardBusy(false)
    Component.onCompleted: {
        if (!remember)
            return
        if (viewSettings.mode === "free")
            boardView.restoreFree(viewSettings.freeX, viewSettings.freeY, viewSettings.freeZoom)
        else if (["overview", "follow", "director", "fill", "driver"].includes(viewSettings.mode))
            boardView.setMode(viewSettings.mode)
        boardView.tiltWanted = viewSettings.tilt
        sidePanel.compact = viewSettings.compactPanel
        screen.docked = viewSettings.dockedPanel
        screen.statusShown = viewSettings.statusBar
        boardView.glossyPieces = viewSettings.glossyPieces
        boardView.board3DWanted = !viewSettings.flatBoard
        boardView.driverCab = viewSettings.driverCab
        boardView.driverRoom = viewSettings.driverRoom
        const r = viewSettings.rotation
        boardView.boardRotation = boardView.freeRotation ? r : Math.round(r / 90) * 90
        boardView.boardRoll = boardView.freeRotation ? viewSettings.roll : 0
        boardView.tiltDegrees = Math.max(0, Math.min(80, viewSettings.tiltAngle))
    }
    Connections {
        target: boardView
        enabled: screen.remember
        function onModeChanged() {
            viewSettings.mode = boardView.mode
            // Turned free where it was: keep that, as it is not yet moved.
            if (boardView.mode === "free") {
                viewSettings.freeX = boardView.freeX
                viewSettings.freeY = boardView.freeY
                viewSettings.freeZoom = boardView.freeZoomFactor
            }
        }
        function onTiltWantedChanged() { viewSettings.tilt = boardView.tiltWanted }
        function onGlossyPiecesChanged() { viewSettings.glossyPieces = boardView.glossyPieces }
        function onBoard3DWantedChanged() { viewSettings.flatBoard = !boardView.board3DWanted }
        function onDriverCabChanged() { viewSettings.driverCab = boardView.driverCab }
        function onDriverRoomChanged() { viewSettings.driverRoom = boardView.driverRoom }
        function onBoardRotationChanged() { viewSettings.rotation = ((boardView.boardRotation % 360) + 360) % 360 }
        function onBoardRollChanged() { viewSettings.roll = ((boardView.boardRoll % 360) + 360) % 360 }
        function onTiltDegreesChanged() { viewSettings.tiltAngle = boardView.tiltDegrees }
        function onFreeXChanged() { if (boardView.mode === "free") viewSettings.freeX = boardView.freeX }
        function onFreeYChanged() { if (boardView.mode === "free") viewSettings.freeY = boardView.freeY }
        function onFreeZoomFactorChanged() { if (boardView.mode === "free") viewSettings.freeZoom = boardView.freeZoomFactor }
    }
    Connections {
        target: sidePanel
        enabled: screen.remember
        function onCompactChanged() { viewSettings.compactPanel = sidePanel.compact }
    }
    Connections {
        target: screen
        enabled: screen.remember
        function onDockedChanged() { viewSettings.dockedPanel = screen.docked }
        function onStatusShownChanged() { viewSettings.statusBar = screen.statusShown }
    }

    // Docked, the side panel, full or narrow, has a column of its own and
    // the board makes room for it; floating, it lies over the board's right
    // side.
    property bool docked: true
    readonly property real panelWidth: 340
    property real boardRoom: !docked ? 0 : sidePanel.compact ? compactPanel.width + 2 * compactPanel.anchors.margins : panelWidth
    Behavior on boardRoom { NumberAnimation { duration: 250; easing.type: Easing.InOutCubic } }
    // The status bar over the board's bottom edge, and how much of it shows.
    property bool statusShown: !Theme.phone
    property real statusRoom: statusShown ? statusBar.implicitHeight : 0
    Behavior on statusRoom { NumberAnimation { duration: 200; easing.type: Easing.InOutCubic } }

    Item {
        anchors.fill: parent

        BoardView {
            id: boardView
            anchors.fill: parent
            anchors.rightMargin: screen.boardRoom
            bottomInset: screen.statusRoom
            diceRolling: sidePanel.compact ? compactPanel.dice.busy : sidePanel.dice.busy
            pointedSquare: sidePanel.pointedSquare
            dimmed: cardPopup.visible || drawPopup.visible || gratuityPopup.visible || noticePopup.visible || sidePanel.assetsShown || sidePanel.bankShown || sidePanel.questionShown || GameController.phase === "gameOver"

            // Menu button: the camera, the settings, rules, leaving.
            ToolButton {
                id: menuButton
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: 10
                width: 40
                height: 40
                down: gameMenu.visible
                ToolTip.visible: hovered && !gameMenu.visible
                ToolTip.text: qsTr("Menu")
                Accessible.name: qsTr("Menu")
                background: Rectangle {
                    radius: 6
                    color: Theme.surface
                    border.color: Theme.surfaceBorder
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: menuButton.down ? Theme.surfaceSelected : menuButton.hovered ? Theme.surfaceHover : "transparent"
                    }
                }
                contentItem: Item {
                    Column {
                        anchors.centerIn: parent
                        spacing: 4
                        Repeater {
                            model: 3
                            Rectangle { width: 18; height: 2; radius: 1; color: Theme.surfaceText }
                        }
                    }
                }
                onClicked: gameMenu.visible ? gameMenu.close() : gameMenu.open()

                DarkMenu {
                    id: gameMenu
                    y: menuButton.height + 4

                    // How the board is looked at: changed while playing.
                    SectionLabel { text: qsTr("Camera") }
                    DarkMenu {
                        title: qsTr("Mode: %1").arg(screen.modeName(boardView.mode))
                        // Items are written out: a Repeater inside a Menu re-creates its
                        // items in the wrong place when the language changes.
                        ViewMenuItem { mode: "overview"; text: screen.modeName(mode); key: "1" }
                        ViewMenuItem { mode: "follow"; text: screen.modeName(mode); key: "2" }
                        ViewMenuItem { mode: "director"; text: screen.modeName(mode); key: "3" }
                        ViewMenuItem { mode: "free"; text: screen.modeName(mode); key: "4" }
                        ViewMenuItem { mode: "fill"; text: screen.modeName(mode); key: "5" }
                        // Needs the 3D board.
                        ViewMenuItem { mode: "driver"; text: screen.modeName(mode); key: "6"; enabled: boardView.board3D }
                    }
                    KeyMenuItem {
                        text: qsTr("Tilt")
                        key: "T"
                        checkable: true
                        enabled: !boardView.fill
                        checked: boardView.tilt
                        onTriggered: boardView.tiltWanted = checked
                    }
                    // On the 3D board it also turns, leans and rolls freely
                    // with the right mouse button or Ctrl and the left.
                    DarkMenu {
                        title: qsTr("Turn board")
                        KeyMenuItem {
                            text: qsTr("Turn left")
                            key: "Q"
                            onTriggered: boardView.turnBy(-1)
                        }
                        KeyMenuItem {
                            text: qsTr("Turn right")
                            key: "E"
                            onTriggered: boardView.turnBy(1)
                        }
                        KeyMenuItem {
                            text: qsTr("Turn back")
                            key: "R"
                            enabled: boardView.turnedAway
                            onTriggered: boardView.turnBack()
                        }
                    }
                    // Help: the rules, the controls, and the version.
                    MenuSeparator {}
                    SectionLabel { text: qsTr("Help") }
                    KeyMenuItem {
                        text: qsTr("Rules")
                        key: "F1"
                        onTriggered: screen.ApplicationWindow.window.toggleRules()
                    }
                    // The help popup: not "Help" again under Help.
                    KeyMenuItem {
                        text: qsTr("Controls")
                        key: "H"
                        onTriggered: helpPopup.open()
                    }
                    // The version, dimmed where the keys are shown.
                    KeyMenuItem {
                        text: qsTr("About")
                        key: Qt.application.version
                        onTriggered: aboutPopup.open()
                    }
                    // The game itself: its settings, set once mostly (how the
                    // board is drawn, the driver's seat, the language and
                    // where things go in the window), full screen, saving,
                    // leaving.
                    MenuSeparator {}
                    SectionLabel { text: qsTr("Game") }
                    DarkMenu {
                        title: qsTr("Settings")
                        SectionLabel { text: qsTr("Board") }
                        KeyMenuItem {
                            text: qsTr("3D board")
                            key: "B"
                            checkable: true
                            // Needs a 3D graphics API.
                            enabled: GraphicsInfo.api !== GraphicsInfo.Software
                            checked: boardView.board3D
                            onTriggered: boardView.board3DWanted = checked
                        }
                        KeyMenuItem {
                            text: qsTr("Glossy pieces")
                            key: "G"
                            checkable: true
                            // Only the 3D board's pieces can shine.
                            enabled: boardView.board3D
                            checked: boardView.glossyPieces
                            onTriggered: boardView.glossyPieces = checked
                        }
                        // From the driver's seat, which only the 3D board has.
                        MenuSeparator { visible: boardView.board3D; height: visible ? implicitHeight : 0 }
                        // Wrapped, to take no room when hidden.
                        Item {
                            visible: boardView.board3D
                            implicitWidth: driverLabel.implicitWidth
                            implicitHeight: visible ? driverLabel.implicitHeight : 0
                            SectionLabel { id: driverLabel; text: screen.modeName("driver") }
                        }
                        KeyMenuItem {
                            text: qsTr("Driver's cab")
                            key: "C"
                            checkable: true
                            visible: boardView.board3D
                            height: visible ? implicitHeight : 0
                            checked: boardView.driverCab
                            onTriggered: boardView.driverCab = checked
                        }
                        KeyMenuItem {
                            text: qsTr("Room round the board")
                            key: "I"
                            checkable: true
                            visible: boardView.board3D
                            height: visible ? implicitHeight : 0
                            checked: boardView.driverRoom
                            onTriggered: boardView.driverRoom = checked
                        }
                        MenuSeparator {}
                        SectionLabel { text: qsTr("Window") }
                        KeyMenuItem {
                            text: qsTr("Narrow side panel")
                            key: "P"
                            checkable: true
                            checked: sidePanel.compact
                            onTriggered: sidePanel.compact = checked
                        }
                        KeyMenuItem {
                            text: qsTr("Status bar")
                            key: "S"
                            checkable: true
                            checked: screen.statusShown
                            onTriggered: screen.statusShown = checked
                        }
                        KeyMenuItem {
                            text: qsTr("Dock side panel")
                            key: "D"
                            checkable: true
                            checked: screen.docked
                            onTriggered: screen.docked = checked
                        }
                        // Not in a build without Qt Multimedia (Sounds).
                        Item {
                            visible: Sounds.available
                            implicitWidth: soundLabel.implicitWidth
                            implicitHeight: visible ? soundLabel.implicitHeight : 0
                            SectionLabel { id: soundLabel; text: qsTr("Sound") }
                        }
                        KeyMenuItem {
                            text: qsTr("Sounds")
                            key: "M"
                            checkable: true
                            visible: Sounds.available
                            height: visible ? implicitHeight : 0
                            checked: Sounds.enabled
                            onTriggered: Sounds.enabled = checked
                        }
                        MenuSeparator {}
                        DarkMenu {
                            id: languageMenu
                            // The language's own name, so it can be found in any.
                            title: qsTr("Language: %1").arg(screen.languageName(GameController.language))
                            // The list does not change, so its items are made
                            // once (see the camera modes above).
                            Instantiator {
                                model: GameController.languages
                                delegate: LanguageMenuItem {
                                    required property var modelData
                                    language: modelData.code
                                    text: modelData.name
                                }
                                onObjectAdded: (index, object) => languageMenu.insertItem(index, object)
                                onObjectRemoved: (index, object) => languageMenu.removeItem(object)
                            }
                        }
                    }
                    KeyMenuItem {
                        text: qsTr("Full screen")
                        key: "F11"
                        checkable: true
                        checked: screen.ApplicationWindow.window ? screen.ApplicationWindow.window.fullScreen : false
                        onTriggered: screen.ApplicationWindow.window.setFullScreen(checked)
                    }
                    // Only the game hosted here, and not once it is over.
                    KeyMenuItem {
                        text: qsTr("Save game…")
                        key: "Ctrl+S"
                        enabled: GameController.canSave
                        onTriggered: saveDialog.ask()
                    }
                    KeyMenuItem {
                        text: qsTr("Leave game…")
                        onTriggered: leaveDialog.open()
                    }
                    KeyMenuItem {
                        text: qsTr("Quit")
                        onTriggered: screen.ApplicationWindow.window.askQuit()
                    }
                }
            }
        }

        // The small side panel at the top right: docked, in a column of its
        // own beside the board; floating, over the board's corner.
        CompactPanel {
            id: compactPanel
            boardSettled: boardView.settled
            turnEndsItself: sidePanel.turnEndsItself
            playerOrder: sidePanel.playerOrder
            // Floating, clear of the status bar below it.
            maxHeight: parent.height - 2 * anchors.margins - (screen.docked ? 0 : boardView.bottomInset)
            docked: screen.docked
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: docked ? 0 : 12
            z: 2
            visible: sidePanel.compact
            opacity: visible ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 200 } }
            onExpand: sidePanel.compact = false
            onShowAssets: (id) => sidePanel.showAssets(id)
            onShowBank: sidePanel.showBank()
            onShowBuild: sidePanel.showBuild()
            onTurnActed: screen.closeDialogs()
            onShowHeadline: headlinePopup.showHeadline(GameController.headline.title || "", GameController.headline.text || "")
        }

        StatusBar {
            id: statusBar
            anchors.left: parent.left
            anchors.right: parent.right
            // Clear of the side panel, also when it floats over the board.
            anchors.rightMargin: screen.docked || sidePanel.compact ? screen.boardRoom : screen.panelWidth + 24
            anchors.bottom: parent.bottom
            anchors.bottomMargin: screen.statusRoom - implicitHeight
            height: implicitHeight
            z: 1
            visible: screen.statusRoom > 0
            hold: !boardView.settled
            onHide: screen.statusShown = false
        }

        // Single stepping (finans --step): what a computer player will do
        // next, done when Next is pressed, once the board has shown the rest.
        Rectangle {
            id: stepBar
            readonly property bool ready: GameController.nextStep !== "" && boardView.settled
            visible: GameController.stepping && GameController.inGame
            anchors.horizontalCenter: boardView.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: screen.statusRoom + 12
            z: 2
            width: Math.min(stepRow.implicitWidth + 24, boardView.width - 24)
            height: stepRow.implicitHeight + 16
            radius: 8
            color: Theme.surface
            border.color: Theme.surfaceBorder
            RowLayout {
                id: stepRow
                anchors.fill: parent
                anchors.margins: 8
                anchors.leftMargin: 12
                spacing: 12
                Label {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 520
                    text: GameController.nextStep !== "" ? GameController.nextStep : qsTr("Waiting…")
                    elide: Text.ElideRight
                    color: stepBar.ready ? Theme.surfaceText : Theme.surfaceTextDim
                }
                FinansButton {
                    text: qsTr("Next (N)")
                    enabled: stepBar.ready
                    onClicked: GameController.step()
                }
            }
        }

        SidePanel {
            id: sidePanel
            boardSettled: boardView.settled
            onDetailsRequested: (kind, key) => boardView.showDetails(kind, key)
            onTurnActed: screen.closeDialogs()
            floating: !screen.docked
            takenRight: compact ? compactPanel.width + 2 * compactPanel.anchors.margins
                                : screen.panelWidth + (floating ? 24 : 0)
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.margins: floating ? 12 : 0
            width: screen.panelWidth
            // Slides out to the right when made small.
            transform: Translate {
                x: sidePanel.compact ? screen.panelWidth + 24 : 0
                Behavior on x { NumberAnimation { duration: 250; easing.type: Easing.InOutCubic } }
            }
        }
    }

    ButtonGroup { id: viewGroup }
    ButtonGroup { id: languageGroup }

    // The menu and its submenus, in the dark style.
    component DarkMenu: Menu {
        // Submenu entries lined up with the others.
        delegate: KeyMenuItem {}
        palette.window: Theme.surface
        palette.windowText: Theme.surfaceText
        palette.text: Theme.surfaceText
        palette.highlight: Theme.surfaceSelected
        palette.highlightedText: Theme.surfaceText
        palette.base: Theme.surfaceRaised
        palette.button: Theme.surfaceRaised
        palette.buttonText: Theme.surfaceText
        palette.mid: Theme.surfaceBorder
        palette.dark: Theme.surfaceBorder
        palette.light: Theme.surfaceBorder
        background: Rectangle {
            implicitWidth: 220
            radius: 8
            color: Theme.surface
            border.color: Theme.surfaceBorder
        }
    }

    // A language's name in itself, from its code.
    function languageName(code) {
        for (const l of GameController.languages) {
            if (l.code === code)
                return l.name
        }
        return code
    }

    // The camera modes' names, in the menu and its Camera entry.
    function modeName(mode) {
        switch (mode) {
        case "overview": return qsTr("Overview")
        case "follow": return qsTr("Follow")
        case "director": return qsTr("Director")
        case "free": return qsTr("Free")
        case "fill": return qsTr("Fill window")
        case "driver": return qsTr("Driver's seat")
        }
        return ""
    }

    // Small heading inside the menu.
    component SectionLabel: Label {
        leftPadding: 12
        topPadding: 6
        bottomPadding: 2
        font.pixelSize: 12
        font.bold: true
        color: Theme.surfaceTextDim
    }

    component ViewMenuItem: KeyMenuItem {
        required property string mode
        checkable: true
        ButtonGroup.group: viewGroup
        checked: boardView.mode === mode
        onTriggered: boardView.setMode(mode)
    }

    component LanguageMenuItem: KeyMenuItem {
        required property string language
        checkable: true
        ButtonGroup.group: languageGroup
        checked: GameController.language === language
        onTriggered: GameController.language = language
    }

    Shortcut { sequence: "1"; onActivated: boardView.setMode("overview") }
    Shortcut { sequence: "2"; onActivated: boardView.setMode("follow") }
    Shortcut { sequence: "3"; onActivated: boardView.setMode("director") }
    Shortcut { sequence: "4"; onActivated: boardView.setMode("free") }
    Shortcut { sequence: "5"; onActivated: boardView.setMode("fill") }
    Shortcut { sequence: "6"; enabled: boardView.board3D; onActivated: boardView.setMode("driver") }
    Shortcut { sequence: "P"; onActivated: sidePanel.compact = !sidePanel.compact }
    Shortcut { sequence: "D"; onActivated: screen.docked = !screen.docked }
    Shortcut { sequence: "S"; onActivated: screen.statusShown = !screen.statusShown }
    Shortcut { sequence: "M"; enabled: Sounds.available; onActivated: Sounds.enabled = !Sounds.enabled }
    Shortcut {
        sequence: "N"
        enabled: stepBar.visible && stepBar.ready
        onActivated: GameController.step()
    }
    Shortcut { sequence: "C"; onActivated: boardView.driverCab = !boardView.driverCab }
    Shortcut { sequence: "I"; onActivated: boardView.driverRoom = !boardView.driverRoom }
    Shortcut { sequence: "G"; onActivated: boardView.glossyPieces = !boardView.glossyPieces }
    Shortcut {
        sequence: "B"
        enabled: boardView.GraphicsInfo.api !== GraphicsInfo.Software
        onActivated: boardView.board3DWanted = !boardView.board3DWanted
    }
    Shortcut { sequence: "Q"; onActivated: boardView.turnBy(-1) }
    Shortcut { sequence: "E"; onActivated: boardView.turnBy(1) }
    Shortcut { sequence: "R"; onActivated: boardView.turnBack() }
    Shortcut { sequence: "T"; enabled: !boardView.fill; onActivated: boardView.tiltWanted = !boardView.tiltWanted }
    Shortcut { sequence: "+"; onActivated: boardView.zoomBy(1.25, boardView.width / 2, boardView.height / 2) }
    Shortcut { sequence: "-"; onActivated: boardView.zoomBy(0.8, boardView.width / 2, boardView.height / 2) }
    Shortcut {
        sequence: "Space"
        onActivated: {
            if (GameController.localTurn && GameController.phase === "awaitRoll" && boardView.settled && !GameController.debtsOpen) {
                screen.closeDialogs()
                GameController.rollDice()
            }
        }
    }

    // A drawn card, in its turn on the board: after the walk to its square.
    // One for a person at this computer waits to be read; one for a
    // computer player, or a person elsewhere, goes by itself.
    function humanHere(id) {
        const p = GameController.players[id]
        return p !== undefined && p.local === true && !p.ai
    }
    CardPopup {
        id: cardPopup
        onClosed: boardView.stepDone("card")
    }
    // The headline lying face up, from the compact side panel.
    CardPopup { id: headlinePopup }
    // Roll or End turn clicked: the dialogs open to look things up close
    // (a player's assets, the bank, a square's or share's details, the
    // headline), so that the board shows what happens next.
    function closeDialogs() {
        sidePanel.closePopups()
        boardView.closeDetails()
        headlinePopup.close()
    }
    // A bond draw, in its turn likewise: it waits when a person here drew
    // it or won.
    BondDrawPopup {
        id: drawPopup
        onClosed: boardView.stepDone("draw")
    }
    // The gratuity on entering the bank, likewise.
    GratuityPopup {
        id: gratuityPopup
        onClosed: boardView.stepDone("gratuity")
    }
    // What happened to a player, and why, likewise: it waits for a person
    // here to close it.
    NoticePopup {
        id: noticePopup
        onClosed: boardView.stepDone("notice")
    }
    Connections {
        target: boardView
        function onCardShown(deck, title, text, who, playerId) {
            cardPopup.confirm = screen.humanHere(playerId)
            cardPopup.showCard(deck, title, text, playerId)
        }
        function onDrawShown(draw) {
            drawPopup.confirm = screen.humanHere(draw.player) || (draw.winners || []).some(w => screen.humanHere(w))
            drawPopup.showDraw(draw)
        }
        function onGratuityShown(gratuity) {
            gratuityPopup.confirm = screen.humanHere(gratuity.player)
            gratuityPopup.showGratuity(gratuity)
        }
        // While the board shows what happened, the computer players wait.
        function onSettledChanged() { GameController.setBoardBusy(!boardView.settled) }
        // The dice, in their turn on the board.
        function onDiceShown(playerId, values) {
            sidePanel.dice.roll(values)
            compactPanel.dice.roll(values)
        }
        function onNoticeShown(notice) {
            noticePopup.confirm = notice.you === true
            noticePopup.showNotice(notice)
        }
        // More to show: a card or draw already seen for a while makes way.
        function onWaitingChanged() {
            if (boardView.waiting > 0) {
                cardPopup.hurry()
                drawPopup.hurry()
                gratuityPopup.hurry()
            }
        }
    }

    // The menu's dialogs pause the game until they are closed.
    SaveGameDialog {
        id: saveDialog
        onOpened: GameController.setPaused(true)
        onClosed: GameController.setPaused(false)
    }
    // What the views, settings and keys do.
    HelpPopup { id: helpPopup }
    Shortcut { sequence: "H"; onActivated: helpPopup.toggle() }
    Shortcut {
        sequence: "Ctrl+S"
        enabled: GameController.canSave
        onActivated: saveDialog.ask()
    }

    // Android's Back leaves the game for the menu, after asking while it
    // goes on. An open dialog or menu takes Back first, and closes.
    Shortcut {
        sequence: "Back"
        enabled: GameController.inGame
        onActivated: {
            if (GameController.phase === "gameOver")
                GameController.leaveGame()
            else
                leaveDialog.open()
        }
    }
    ConfirmDialog {
        id: leaveDialog
        title: qsTr("Leave the game?")
        onOpened: GameController.setPaused(true)
        onClosed: GameController.setPaused(false)
        onAccepted: {
            GameController.leaveGame()
        }
    }

    DialogBackground {
        anchors.centerIn: parent
        visible: GameController.phase === "gameOver"
        width: 420
        height: overColumn.implicitHeight + 56
        accent: Theme.accent
        Column {
            id: overColumn
            anchors.centerIn: parent
            width: parent.width - 48
            spacing: 12
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("%1 wins!").arg(GameController.players[GameController.winnerId] ? GameController.players[GameController.winnerId].name : "")
                font.pixelSize: 30
                font.bold: true
                color: Theme.accent
            }
            FinansButton {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Back to menu")
                onClicked: {
                    GameController.leaveGame()
                }
            }
        }
        // A game hosted elsewhere, checked (core/fairplay.h): the result as a
        // shield in the corner, like a seal, told in full by FairPlayPopup.
        FairPlayBadge {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 8
            visible: GameController.fairPlay !== ""
            ok: GameController.fairPlayOk
            onClicked: fairPlayPopup.open()
        }
    }
    FairPlayPopup { id: fairPlayPopup }
    AboutPopup { id: aboutPopup }
}
