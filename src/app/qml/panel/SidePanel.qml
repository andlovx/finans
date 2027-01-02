// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Rectangle {
    id: panel
    color: Theme.surface
    clip: true
    // Over the board rather than beside it: a box like the dialogs.
    property bool floating: false
    radius: floating ? 10 : 0
    border.color: Theme.surfaceBorder
    border.width: floating ? 1 : 0
    // Hidden, with CompactPanel over the board instead (GameScreen).
    property bool compact: false
    property var dice: diceView
    // The board has shown everything that happened: the next throw and
    // choices wait for it.
    property bool boardSettled: true
    // The "Build" box folded to its heading.
    property bool buildsFolded: false
    function showAssets(id) {
        if (!assetsPopup.showing || !assetsPopup.covered) {
            assetsPopup.toggle(id)
            return
        }
        assetsPopup.playerId = id
        assetsPopup.refresh()
        bringUp(assetsPopup)
    }
    // Under the assets it comes up as it was left.
    function showBank() {
        if (bankPopup.showing && bankPopup.covered)
            bringUp(bankPopup)
        else
            bankPopup.show()
    }
    // On its most useful tab, also when it lies under the assets.
    function openBank() {
        bankPopup.show()
        if (sharedFrame.width > 0)
            bringUp(bankPopup)
    }
    function showBuild() { buildPopup.show() }
    function closePopups() {
        assetsPopup.close()
        bankPopup.close()
        buildPopup.close()
    }
    // Roll or End turn was clicked: the open dialogs close (GameScreen).
    signal turnActed()

    readonly property var current: GameController.players[GameController.currentPlayerId] || ({})
    readonly property bool myTurn: GameController.localTurn
    readonly property string phase: GameController.phase
    // The players as listed here and in the compact panel: in the order of
    // play, drawn by lot, turned round to begin with the first person playing
    // at this device, so who plays after them follows below. Without one, as
    // drawn.
    readonly property var playerOrder: {
        const order = GameController.turnOrder
        const players = GameController.players
        const first = order.findIndex(id => {
            const p = players[id]
            return p && p.local && !p.ai
        })
        return first <= 0 ? order : order.slice(first).concat(order.slice(0, first))
    }
    // A bond on offer this turn (rule a: squares 59 and 60, the great draw).
    readonly property var bondOffer: myTurn && phase === "awaitEndTurn"
                                     ? GameController.purchases.find(o => o.kind === "bond") : undefined
    // Landed, with nothing on offer that only this turn allows (a bond on
    // 59 and 60, business on 45, building on a plot passed or stopped on,
    // buying with a site permit), the turn ends by itself a moment after
    // the board has settled. Mortgaging and selling go on at any time, so
    // they do not hold it up; an open bank or assets popup does, and so does
    // a debt being settled (the engine refuses everything else meanwhile).
    readonly property bool turnEndsItself: myTurn && phase === "awaitEndTurn" && boardSettled
                                           && !GameController.debtsOpen
                                           && GameController.purchases.length === 0
                                           && GameController.builds.length === 0
                                           && !bankPopup.visible && !assetsPopup.visible
    Timer {
        interval: 1200
        running: panel.turnEndsItself
        onTriggered: if (panel.turnEndsItself) GameController.endTurn()
    }

    // A plot, share or bond clicked in the assets or the bank: see
    // BoardView.showDetails().
    signal detailsRequested(string kind, var key)
    PlayerAssetsPopup { id: assetsPopup; frame: panel.sharedFrame; onDetailsRequested: (kind, key) => panel.detailsRequested(kind, key) }
    readonly property bool assetsShown: assetsPopup.visible
    BankPopup { id: bankPopup; frame: panel.sharedFrame; onDetailsRequested: (kind, key) => panel.detailsRequested(kind, key) }
    readonly property bool bankShown: bankPopup.visible
    // The build list beside the narrow panel (CompactPanel); the full panel
    // has its own.
    onCompactChanged: if (!compact) buildPopup.close()
    BuildPopup {
        id: buildPopup
        onBuildRequested: (o) => panel.startBuild(o)
        onSquarePointed: (square) => panel.pointedSquare = square
        onDetailsRequested: (square) => panel.detailsRequested("square", square)
    }
    // Dialogs that leave the game usable: they dim only the board.
    readonly property bool questionShown: auctionPopup.visible || debtPopup.visible || choicePopup.visible

    // On a phone, too small for both, a player's assets and the bank share
    // one frame beside the panel, whose buttons and players stay in reach:
    // the one asked for comes on top, the other stays as it was under it.
    // Closing the one on top closes the frame.
    property real takenRight: 0 // the width the panel shown takes (GameScreen)
    readonly property rect sharedFrame: {
        const room = bankPopup.parent
        if (!Theme.phone || !room)
            return Qt.rect(0, 0, 0, 0)
        // Clear of the camera's cutout, as the game is.
        const safe = room.SafeArea.margins
        const left = safe.left
        const right = room.width - safe.right - takenRight
        const w = Math.min(540, right - left - 16)
        return Qt.rect((left + right - w) / 2, 8, w, room.height - 16)
    }
    function bringUp(popup) {
        const other = popup === bankPopup ? assetsPopup : bankPopup
        // Under other dialogs all the same: a question the bank asks.
        popup.z = 0
        other.z = -1
        popup.covered = false
        other.covered = other.showing
        popup.forceActiveFocus()
    }
    function closeFrame(popup, other) {
        if (!popup.covered && other.showing)
            other.close()
    }

    // Elsewhere, a player's assets and the bank open together: side by side, the
    // assets on the left, their tops in line. The one already open glides to
    // its place while the other fades in at its own; when the bank closes,
    // the assets glide back to where they were. Only placing them glides: a
    // dialog dragged by its header follows the pointer.
    property bool paired: false
    property point assetsWere: Qt.point(-1, -1)
    function pairPlaces() {
        const gap = 16
        const room = bankPopup.parent
        const left = Math.max(20, (room.width - assetsPopup.width - gap - bankPopup.width) / 2)
        const top = Math.max(0, (room.height - bankPopup.height) / 2)
        return {
            assets: Qt.point(left, Math.max(0, Math.min(top, room.height - assetsPopup.height))),
            bank: Qt.point(Math.max(left, Math.min(left + assetsPopup.width + gap, room.width - bankPopup.width - 20)), top)
        }
    }
    // `opening`: the dialog that opens at its place; the other glides.
    function pair(opening) {
        assetsWere = Qt.point(assetsPopup.x, assetsPopup.y)
        const at = pairPlaces()
        paired = true
        if (opening === bankPopup) {
            bankPopup.x = at.bank.x
            bankPopup.y = at.bank.y
            glide(assetsGlide, at.assets)
        } else {
            assetsPopup.x = at.assets.x
            assetsPopup.y = at.assets.y
            glide(bankGlide, at.bank)
        }
    }
    function glide(animation, to) {
        animation.stop()
        animation.to = to
        animation.start()
    }
    component Glide: ParallelAnimation {
        id: glideAnimation
        property var target
        property point to
        NumberAnimation { target: glideAnimation.target; property: "x"; to: glideAnimation.to.x; duration: 250; easing.type: Easing.InOutCubic }
        NumberAnimation { target: glideAnimation.target; property: "y"; to: glideAnimation.to.y; duration: 250; easing.type: Easing.InOutCubic }
    }
    Glide { id: assetsGlide; target: assetsPopup }
    Glide { id: bankGlide; target: bankPopup }
    Connections {
        target: assetsPopup
        function onAboutToShow() {
            if (assetsPopup.framed)
                panel.bringUp(assetsPopup)
            else if (bankPopup.showing)
                panel.pair(assetsPopup)
        }
        function onAboutToHide() {
            if (assetsPopup.framed)
                panel.closeFrame(assetsPopup, bankPopup)
            panel.paired = false
            assetsGlide.stop()
        }
    }
    Connections {
        target: bankPopup
        function onAboutToShow() {
            if (bankPopup.framed)
                panel.bringUp(bankPopup)
            else if (assetsPopup.showing)
                panel.pair(bankPopup)
        }
        function onAboutToHide() {
            if (bankPopup.framed)
                panel.closeFrame(bankPopup, assetsPopup)
            bankGlide.stop()
            if (panel.paired && assetsPopup.showing)
                panel.glide(assetsGlide, panel.assetsWere)
            panel.paired = false
        }
    }
    // The window resized: straight to their places.
    Connections {
        target: bankPopup.parent
        enabled: panel.paired
        function onWidthChanged() { panel.placePair() }
        function onHeightChanged() { panel.placePair() }
    }
    function placePair() {
        assetsGlide.stop()
        bankGlide.stop()
        const at = pairPlaces()
        assetsPopup.x = at.assets.x
        assetsPopup.y = at.assets.y
        bankPopup.x = at.bank.x
        bankPopup.y = at.bank.y
    }
    // A building: asked first when it uses a site permit not yet used this
    // turn (rule h), then when loans and sales must pay for it (rule b).
    function startBuild(o) {
        if (o.permit && !o.permitInUse)
            permitConfirm.ask(o)
        else
            finishBuild(o)
    }
    function finishBuild(o) {
        if (o.affordable)
            GameController.build(o.square)
        else
            buildConfirm.ask(o)
    }
    ConfirmDialog {
        id: permitConfirm
        property var offer: ({})
        function ask(o) {
            offer = o
            open()
        }
        parent: Overlay.overlay
        width: Math.min(460, parent ? parent.width - 40 : 460)
        title: qsTr("Use site permit %1?").arg(permitConfirm.offer.permit || "")
        contentItem: Text {
            leftPadding: Theme.dialogPadding
            rightPadding: Theme.dialogPadding
            wrapMode: Text.WordWrap
            text: qsTr("Do you want to use site permit %1 to build on %2? It goes back to the bank when your turn ends, and until then it covers every building.")
                  .arg(permitConfirm.offer.permit || "")
                  .arg(GameController.squareLabel(permitConfirm.offer.square || 0))
            font.pixelSize: 14
            color: Theme.surfaceText
        }
        onAccepted: panel.finishBuild(offer)
    }
    // A building the cash does not pay for: the loans and sales that would,
    // taken first if the player agrees (rule b).
    ConfirmDialog {
        id: buildConfirm
        property var offer: ({})
        function ask(o) {
            offer = o
            open()
        }
        parent: Overlay.overlay
        width: Math.min(460, parent ? parent.width - 40 : 460)
        title: qsTr("Build with loans?")
        contentItem: ColumnLayout {
            spacing: 6
            Text {
                Layout.fillWidth: true
                Layout.leftMargin: Theme.dialogPadding
                Layout.rightMargin: Theme.dialogPadding
                wrapMode: Text.WordWrap
                text: qsTr("%1 costs %2 and you have %3. Building first takes these loans and sales:")
                      .arg(buildConfirm.offer.label || "")
                      .arg(GameController.formatMoney(buildConfirm.offer.price || 0))
                      .arg(GameController.formatMoney(panel.current.cash || 0))
                font.pixelSize: 14
                color: Theme.surfaceText
            }
            Repeater {
                model: buildConfirm.offer.plan || []
                RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dialogPadding
                    Layout.rightMargin: Theme.dialogPadding
                    spacing: 8
                    Text {
                        Layout.fillWidth: true
                        text: "• " + modelData.text
                        elide: Text.ElideRight
                        font.pixelSize: 14
                        color: Theme.surfaceText
                    }
                    Text {
                        text: "+" + GameController.formatMoney(modelData.price)
                        font.pixelSize: 14
                        font.bold: true
                        color: "#8fd6a8"
                    }
                }
            }
        }
        onAccepted: GameController.build(offer.square, true)
    }

    // Not enough cash: the suggested loans and sales, or the bank.
    DebtPopup {
        id: debtPopup
        ready: panel.boardSettled
        bankOpen: bankPopup.visible
        onBankRequested: panel.openBank()
    }
    AuctionPopup { id: auctionPopup; ready: panel.boardSettled }
    ChoicePopup {
        id: choicePopup
        ready: panel.boardSettled
        bankOpen: bankPopup.visible
        onBankRequested: panel.openBank()
        // Where an option leads: marked on the board, its details shown.
        onSquarePointed: (square) => {
            panel.pointedSquare = square
            if (square > 0)
                panel.detailsRequested("square", square)
        }
    }
    // The square a choice's option leads to, while the pointer is on it.
    property int pointedSquare: 0

    ColumnLayout {
        id: sideColumn
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10
        visible: !panel.compact

        // Everything above the chat; it scrolls when it does not fit, and
        // leaves the chat and the events at least `minMessages` high: less
        // on a phone, where the players come first.
        Flickable {
            id: topScroll
            readonly property real minMessages: Theme.phone ? 90 : 160
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(topColumn.implicitHeight, sideColumn.height - minMessages - sideColumn.spacing)
            contentWidth: width
            contentHeight: topColumn.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: topScroll.contentHeight > topScroll.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
            ColumnLayout {
                id: topColumn
                // Room for the scroll bar when it shows.
                width: topScroll.width - (topScroll.contentHeight > topScroll.height ? 12 : 0)
                spacing: 10

                // Whose turn
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 64
                    radius: 6
                    color: Theme.surfaceRaised
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 10
                        Image {
                            source: panel.current.marker ? GameController.markerSource(panel.current.marker) : ""
                            sourceSize: Qt.size(80, 45)
                        }
                        ColumnLayout {
                            spacing: 0
                            Text {
                                text: GameController.phase === "gameOver"
                                      ? qsTr("Game over")
                                      : qsTr("%1's turn").arg(panel.current.name || "")
                                color: Theme.surfaceText
                                font.pixelSize: 18
                                font.bold: true
                            }
                            Text {
                                text: panel.current.ai ? (panel.current.levelName ? qsTr("Computer (%1) is thinking...").arg(panel.current.levelName)
                                                                                  : qsTr("Computer is thinking..."))
                                      : panel.myTurn ? qsTr("Your move") : qsTr("Waiting for another player")
                                color: Theme.surfaceTextDim
                                font.pixelSize: 13
                            }
                        }
                        Item { Layout.fillWidth: true }
                        ToolButton {
                            Layout.alignment: Qt.AlignTop
                            text: "»"
                            font.pixelSize: 18
                            palette.buttonText: Theme.surfaceTextDim
                            onClicked: panel.compact = true
                            Accessible.name: qsTr("Make the side panel narrow")
                        }
                    }
                }

                // Dice and actions
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    DiceView { id: diceView; values: GameController.lastDice.length ? GameController.lastDice : [1, 1] }
                    Item { Layout.fillWidth: true }
                    FinansButton {
                        text: qsTr("Roll")
                        enabled: panel.myTurn && panel.phase === "awaitRoll" && !diceView.rolling && panel.boardSettled
                                 && !GameController.debtsOpen
                        onClicked: { panel.turnActed(); GameController.rollDice() }
                    }
                }

                // The Finanstidningen headline lying face up (rule d), in the dark
                // style with the newspaper's orange.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: headlineColumn.implicitHeight + 20
                    visible: GameController.headline.title !== undefined
                    radius: 8
                    color: Theme.surfaceRaised
                    border.color: Theme.tidningOrange
                    border.width: 2
                    ColumnLayout {
                        id: headlineColumn
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 3
                        Text {
                            Layout.fillWidth: true
                            text: "FINANSTIDNINGEN"
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 1.5
                            color: Theme.tidningOrange
                        }
                        Text {
                            Layout.fillWidth: true
                            text: GameController.headline.title || ""
                            wrapMode: Text.WordWrap
                            font.pixelSize: 15
                            font.bold: true
                            color: Theme.surfaceText
                        }
                        Text {
                            Layout.fillWidth: true
                            text: GameController.headline.text || ""
                            wrapMode: Text.WordWrap
                            font.pixelSize: 11
                            color: Theme.surfaceTextDim
                        }
                    }
                }

                // The bank: buying (rule a), deposits, loans and sales (rule b).
                // Green when there is something to buy or bank here.
                // Out of turn: loans and sales at any time (rule b).
                FinansButton {
                    Layout.fillWidth: true
                    readonly property var banker: GameController.players[GameController.bankPlayer] || ({})
                    visible: !panel.myTurn && GameController.bankPlayer >= 0 && banker.cartel !== "member"
                             && panel.phase !== "gameOver"
                    text: qsTr("Bank: loans and sales…")
                    tint: "#56606f"
                    onClicked: panel.showBank()
                }
                FinansButton {
                    Layout.fillWidth: true
                    // Cartel members leave all business to the director.
                    // During an auction too: loans and sales for a bid (rule b).
                    visible: panel.myTurn && (panel.phase === "awaitRoll" || panel.phase === "awaitEndTurn"
                                              || panel.phase === "awaitBids")
                             && panel.current.cartel !== "member"
                    readonly property bool inBank: GameController.purchases.length > 0 || GameController.canDeposit
                                                   || GameController.canWithdraw
                    text: inBank ? qsTr("Bank: buy and deposit…") : qsTr("Bank: loans and sales…")
                    tint: inBank ? Theme.arrowGreen : "#56606f"
                    onClicked: panel.showBank()
                }

                // Rule a: building on your own plots passed or stopped on this turn.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buildColumn.implicitHeight + 20
                    visible: panel.myTurn && GameController.builds.length > 0
                    radius: 6
                    color: Theme.surfaceRaised
                    border.color: Theme.surfaceBorder
                    ColumnLayout {
                        id: buildColumn
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6
                        // The heading folds the list away: with site permit A it can be long.
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Build (%1)").arg(GameController.builds.length) + (panel.buildsFolded ? "  ▸" : "  ▾")
                            font.pixelSize: 13
                            font.bold: true
                            color: Theme.surfaceTextDim
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: panel.buildsFolded = !panel.buildsFolded
                            }
                        }
                        BuildList {
                            Layout.fillWidth: true
                            visible: !panel.buildsFolded
                            onBuildRequested: (o) => panel.startBuild(o)
                            onSquarePointed: (square) => panel.pointedSquare = square
                            onDetailsRequested: (square) => panel.detailsRequested("square", square)
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buyColumn.implicitHeight + 20
                    visible: panel.phase === "awaitBuyDecision" && panel.myTurn
                    radius: 6
                    color: Theme.surfaceRaised
                    border.color: Theme.accent
                    ColumnLayout {
                        id: buyColumn
                        anchors.fill: parent
                        anchors.margins: 10
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            readonly property var sq: GameController.square(GameController.pendingSquare)
                            text: qsTr("Buy %1 for %2?").arg(sq.name || "").arg(GameController.formatMoney(sq.price || 0))
                            font.pixelSize: 16
                            font.bold: true
                            color: Theme.surfaceText
                        }
                        RowLayout {
                            FinansButton { text: qsTr("Buy"); tint: Theme.arrowGreen; onClicked: GameController.buyProperty() }
                            FinansButton { text: qsTr("No thanks"); tint: "#56606f"; onClicked: GameController.declineProperty() }
                        }
                    }
                }

                // A bond may be bought, as a plot stopped on above; it is picked by
                // its number in the bank.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: bondColumn.implicitHeight + 20
                    visible: panel.bondOffer !== undefined && !bankPopup.visible
                    radius: 6
                    color: Theme.surfaceRaised
                    border.color: Theme.accent
                    ColumnLayout {
                        id: bondColumn
                        anchors.fill: parent
                        anchors.margins: 10
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("Buy a bond for %1?").arg(GameController.formatMoney(panel.bondOffer ? panel.bondOffer.price : 0))
                            font.pixelSize: 16
                            font.bold: true
                            color: Theme.surfaceText
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("One bond, picked by its number in the bank, until the turn ends.")
                            font.pixelSize: 12
                            color: Theme.surfaceTextDim
                        }
                        FinansButton { text: qsTr("Choose a bond…"); tint: Theme.arrowGreen; onClicked: panel.showBank() }
                    }
                }

                FinansButton {
                    Layout.fillWidth: true
                    text: qsTr("End turn")
                    visible: panel.myTurn && panel.phase === "awaitEndTurn" && !panel.turnEndsItself
                    enabled: !GameController.debtsOpen
                    onClicked: { panel.turnActed(); GameController.endTurn() }
                }

                // Players
                Text { text: qsTr("Players"); font.pixelSize: 13; font.bold: true; color: Theme.surfaceTextDim }
                Repeater {
                    model: panel.playerOrder
                    Rectangle {
                        id: card
                        required property var modelData
                        readonly property int playerId: modelData
                        readonly property var p: GameController.players[playerId] || ({})
                        readonly property string status: [card.p.cartel === "director" ? qsTr("cartel director")
                                                          : card.p.cartel === "member" ? qsTr("in the cartel") : "",
                                                          card.p.skipTurns > 0 ? qsTr("in prison (%1)").arg(card.p.skipTurns) : "",
                                                          card.p.prisonPending ? qsTr("to prison after this turn") : "",
                                                          card.p.vehicle ? qsTr("ticket: %1").arg(card.p.vehicle) : ""]
                                                         .filter(s => s.length > 0).join(" · ")
                        Layout.fillWidth: true
                        // On a phone one line shorter: the counts are in the assets.
                        Layout.preferredHeight: Theme.phone ? 48 : status.length > 0 ? 76 : 62
                        radius: 5
                        color: cardMouse.containsMouse ? Theme.surfaceHover
                             : GameController.currentPlayerId === playerId ? Theme.surfaceSelected : Theme.surfaceRaised
                        border.color: p.color || "gray"
                        border.width: GameController.currentPlayerId === playerId ? 3 : 1
                        opacity: p.bankrupt ? 0.5 : 1

                        MouseArea {
                            id: cardMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: assetsPopup.toggle(card.playerId)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 8
                            Image {
                                source: card.p.marker ? GameController.markerSource(card.p.marker) : ""
                                sourceSize: Theme.phone ? Qt.size(40, 22) : Qt.size(55, 31)
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Text {
                                        // Whole pixels, rounded up: the layout rounds down,
                                        // and a fraction of one cut "Player 1" to "Player…".
                                        Layout.preferredWidth: Math.ceil(implicitWidth)
                                        Layout.maximumWidth: Math.ceil(implicitWidth)
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        text: card.p.name || ""
                                        font.bold: true
                                        font.strikeout: card.p.bankrupt === true
                                        color: Theme.surfaceText
                                    }
                                    SkillBadge {
                                        visible: card.p.ai === true
                                        rank: card.p.levelRank || 0
                                        label: card.p.levelName || ""
                                        tint: card.p.color || Theme.accent
                                    }
                                    Item { Layout.fillWidth: true }
                                }
                                Text {
                                    visible: !Theme.phone
                                    text: qsTr("Plots %1 · Shares %2 · Bonds %3").arg(card.p.properties || 0).arg(card.p.stocks || 0).arg(card.p.bonds || 0)
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    font.pixelSize: 11
                                    color: Theme.surfaceTextDim
                                }
                                Text {
                                    visible: card.status.length > 0
                                    text: card.status
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    font.pixelSize: 11
                                    color: Theme.accent
                                }
                            }
                            // The total of all assets, and below it the cash.
                            ColumnLayout {
                                spacing: 0
                                Text {
                                    Layout.alignment: Qt.AlignRight
                                    text: GameController.formatMoney(card.p.total || 0)
                                    font.pixelSize: Theme.phone ? 13 : 15
                                    font.bold: true
                                    color: (card.p.total || 0) < 0 ? Theme.surfaceNegative : Theme.surfaceText
                                }
                                Text {
                                    Layout.alignment: Qt.AlignRight
                                    text: GameController.formatMoney(card.p.cash || 0)
                                    font.pixelSize: Theme.phone ? 13 : 15
                                    font.bold: true
                                    color: (card.p.cash || 0) < 0 ? Theme.surfaceNegative : Theme.surfaceText
                                }
                            }
                        }
                    }
                }
            }
        }

        // Chat and the event log
        MessagesPanel {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
