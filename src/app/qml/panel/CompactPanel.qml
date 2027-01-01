// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The side panel made small, to give the board the room: a box at the
// board's top right, as tall as its content or `maxHeight` (docked, filling
// its column), with the dice, the moves of the player at this computer,
// and every player's marker and total, whose turn it is marked among them.
// Too tall, only the players scroll. The chat and the event log are left
// out; the list of what to build opens in a dialog of its own (BuildPopup),
// anything more opens the full panel.
Rectangle {
    id: compact
    property alias dice: diceView
    // The board has shown everything that happened (see SidePanel).
    property bool boardSettled: true
    property bool turnEndsItself: false // SidePanel.turnEndsItself
    readonly property var current: GameController.players[GameController.currentPlayerId] || ({})
    readonly property bool myTurn: GameController.localTurn
    readonly property string phase: GameController.phase
    // The players in the order they are listed (SidePanel.playerOrder).
    property var playerOrder: GameController.turnOrder
    // The most it may be high; past that the list of players scrolls.
    property real maxHeight: Infinity
    // Docked, it fills its column beside the board: as high as maxHeight
    // whatever its content, square and without a border, like the docked
    // side panel. Floating, it is a box like the dialogs.
    property bool docked: false

    signal expand()
    signal showAssets(int playerId)
    signal showBank()
    signal showBuild()
    signal showHeadline()
    // Roll or End turn was clicked: the open dialogs close (GameScreen).
    signal turnActed()

    width: 112
    height: docked ? maxHeight : Math.min(column.implicitHeight + 16, maxHeight)
    radius: docked ? 0 : 10
    color: Theme.surface
    border.color: Theme.surfaceBorder
    border.width: docked ? 0 : 1

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        ToolButton {
            Layout.alignment: Qt.AlignHCenter
            text: "«"
            font.pixelSize: 18
            palette.buttonText: Theme.surfaceText
            onClicked: compact.expand()
            Accessible.name: qsTr("Show the full side panel")
        }

        DiceView {
            id: diceView
            Layout.alignment: Qt.AlignHCenter
            dieSize: 34
            spacing: 8
            values: GameController.lastDice.length ? GameController.lastDice : [1, 1]
        }

        // The moves of the player at this computer.
        SmallButton {
            text: qsTr("Roll")
            visible: compact.myTurn && compact.phase === "awaitRoll"
            enabled: !diceView.rolling && compact.boardSettled && !GameController.debtsOpen
            onClicked: { compact.turnActed(); GameController.rollDice() }
        }
        SmallButton {
            text: qsTr("Bank")
            // Out of turn too, for loans and sales (rule b).
            readonly property var banker: GameController.players[GameController.bankPlayer] || ({})
            visible: compact.myTurn ? (compact.phase === "awaitRoll" || compact.phase === "awaitEndTurn"
                                       || compact.phase === "awaitBids")
                                      && compact.current.cartel !== "member"
                                    : GameController.bankPlayer >= 0 && banker.cartel !== "member" && compact.phase !== "gameOver"
            readonly property bool inBank: GameController.purchases.length > 0 || GameController.canDeposit
                                           || GameController.canWithdraw
            tint: inBank ? Theme.arrowGreen : Theme.buttonNeutral
            onClicked: compact.showBank()
        }
        SmallButton {
            text: qsTr("Build…")
            visible: compact.myTurn && GameController.builds.length > 0
            // Green when the cash pays for one of them, grey otherwise.
            tint: GameController.builds.some(o => o.affordable) ? Theme.arrowGreen : Theme.buttonNeutral
            onClicked: compact.showBuild()
        }
        // Buying the square stopped on.
        ColumnLayout {
            Layout.fillWidth: true
            visible: compact.phase === "awaitBuyDecision" && compact.myTurn
            spacing: 4
            readonly property var sq: GameController.square(GameController.pendingSquare)
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: qsTr("Buy %1?").arg(parent.sq.name || "")
                font.pixelSize: 12
                font.bold: true
                color: Theme.surfaceText
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: GameController.formatMoney(parent.sq.price || 0)
                font.pixelSize: 11
                color: Theme.surfaceTextDim
            }
            SmallButton { text: qsTr("Buy"); tint: Theme.arrowGreen; onClicked: GameController.buyProperty() }
            SmallButton { text: qsTr("No thanks"); tint: Theme.buttonNeutral; onClicked: GameController.declineProperty() }
        }
        // A bond on offer this turn: picked in the bank.
        Text {
            Layout.fillWidth: true
            visible: bondButton.visible
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: qsTr("Buy a bond?")
            font.pixelSize: 12
            font.bold: true
            color: Theme.surfaceText
        }
        SmallButton {
            id: bondButton
            text: qsTr("Choose a bond…")
            visible: compact.myTurn && compact.phase === "awaitEndTurn"
                     && GameController.purchases.some(o => o.kind === "bond")
            tint: Theme.arrowGreen
            onClicked: compact.showBank()
        }
        SmallButton {
            text: qsTr("End turn")
            visible: compact.myTurn && compact.phase === "awaitEndTurn" && !compact.turnEndsItself
            enabled: !GameController.debtsOpen
            onClicked: { compact.turnActed(); GameController.endTurn() }
        }

        // The Finanstidningen headline lying face up, as a hint; a click
        // shows the card.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 22
            visible: GameController.headline.title !== undefined
            radius: 4
            color: Theme.surfaceRaised
            border.color: Theme.tidningOrange
            Text {
                anchors.centerIn: parent
                width: parent.width - 8
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: GameController.headline.title || ""
                font.pixelSize: 10
                font.bold: true
                color: Theme.tidningOrange
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: compact.showHeadline()
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.surfaceBorder }

        // Players: marker and total; a click shows the assets. Only they
        // scroll, when the box would be taller than it may be.
        ListView {
            id: playerList
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: contentHeight
            // At least one card shows.
            Layout.minimumHeight: Math.min(contentHeight, 56)
            spacing: column.spacing
            model: compact.playerOrder
            interactive: contentHeight > height + 1
            clip: interactive
            boundsBehavior: Flickable.StopAtBounds
            ScrollIndicator.vertical: ScrollIndicator { }
            delegate: Rectangle {
                id: card
                required property var modelData
                readonly property int playerId: modelData
                readonly property var p: GameController.players[playerId] || ({})
                readonly property bool current: GameController.currentPlayerId === playerId
                width: ListView.view.width
                height: 56
                radius: 5
                color: cardMouse.containsMouse ? Theme.surfaceHover : current ? Theme.surfaceSelected : Theme.surfaceRaised
                border.color: p.color || "gray"
                border.width: current ? 3 : 1
                opacity: p.bankrupt ? 0.5 : 1
                Column {
                    anchors.centerIn: parent
                    spacing: 2
                    Image {
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: card.p.marker ? GameController.markerSource(card.p.marker) : ""
                        sourceSize: Qt.size(48, 27)
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: GameController.formatMoney(card.p.total || 0)
                        font.pixelSize: 11
                        font.bold: true
                        color: (card.p.total || 0) < 0 ? Theme.surfaceNegative : Theme.surfaceText
                    }
                }
                MouseArea {
                    id: cardMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: compact.showAssets(card.playerId)
                }
            }
        }
    }

    component SmallButton: FinansButton {
        Layout.fillWidth: true
        font.pixelSize: 13
        padding: 6
    }
}
