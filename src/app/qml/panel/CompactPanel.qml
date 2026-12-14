// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The side panel made small, to give the board the room: a box over the
// board's top right corner, as tall as its content, with whose turn it is,
// the dice and the moves of the player at this computer, and every player's
// marker and total. The chat and the event log are left out; anything more
// opens the full panel.
Rectangle {
    id: compact
    property alias dice: diceView
    // The board has shown everything that happened (see SidePanel).
    property bool boardSettled: true
    property bool turnEndsItself: false // SidePanel.turnEndsItself
    readonly property var current: GameController.players[GameController.currentPlayerId] || ({})
    readonly property bool myTurn: GameController.localTurn
    readonly property string phase: GameController.phase

    signal expand()
    signal showAssets(int playerId)
    signal showBank()

    width: 112
    height: column.implicitHeight + 16
    radius: 10
    color: Theme.surface
    border.color: Theme.surfaceBorder

    Connections {
        target: GameController
        function onDiceRolled(playerId, values) { diceView.roll(values) }
    }

    ColumnLayout {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8
        spacing: 8

        ToolButton {
            Layout.alignment: Qt.AlignHCenter
            text: "«"
            font.pixelSize: 18
            palette.buttonText: Theme.surfaceText
            onClicked: compact.expand()
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("Show the full side panel (P)")
            Accessible.name: qsTr("Show the full side panel")
        }

        // Whose turn
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            radius: 6
            color: Theme.surfaceRaised
            border.color: compact.current.color || Theme.surfaceBorder
            Image {
                anchors.centerIn: parent
                source: compact.current.marker ? GameController.markerSource(compact.current.marker) : ""
                sourceSize: Qt.size(64, 36)
            }
            ToolTip.visible: turnMouse.containsMouse
            ToolTip.text: GameController.phase === "gameOver" ? qsTr("Game over")
                                                              : qsTr("%1's turn").arg(compact.current.name || "")
            MouseArea { id: turnMouse; anchors.fill: parent; hoverEnabled: true }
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
            enabled: !diceView.rolling && compact.boardSettled
            onClicked: GameController.rollDice()
        }
        SmallButton {
            text: qsTr("Bank")
            // Out of turn too, for loans and sales (rule b).
            readonly property var banker: GameController.players[GameController.bankPlayer] || ({})
            visible: compact.myTurn ? (compact.phase === "awaitRoll" || compact.phase === "awaitEndTurn")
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
            tint: Theme.arrowGreen
            onClicked: compact.expand()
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
        SmallButton {
            text: qsTr("End turn")
            visible: compact.myTurn && compact.phase === "awaitEndTurn" && !compact.turnEndsItself
            onClicked: GameController.endTurn()
        }

        // The Finanstidningen headline lying face up, as a hint.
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
            ToolTip.visible: headlineMouse.containsMouse
            ToolTip.text: (GameController.headline.title || "") + "\n" + (GameController.headline.text || "")
            MouseArea { id: headlineMouse; anchors.fill: parent; hoverEnabled: true }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.surfaceBorder }

        // Players: marker and total; a click shows the assets.
        Repeater {
            // In the order of play, drawn by lot.
            model: GameController.turnOrder
            Rectangle {
                id: card
                required property var modelData
                readonly property int playerId: modelData
                readonly property var p: GameController.players[playerId] || ({})
                readonly property bool current: GameController.currentPlayerId === playerId
                Layout.fillWidth: true
                Layout.preferredHeight: 56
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
                    ToolTip.visible: containsMouse
                    ToolTip.delay: 400
                    ToolTip.text: (card.p.name || "") + (card.p.ai && card.p.levelName ? " (" + card.p.levelName + ")" : "")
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
