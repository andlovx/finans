// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Everything one player owns. Opened by clicking a player in the side panel;
// stays up to date while the game goes on. Not modal, and can be dragged by
// its header, so the board stays visible and usable while it is open.
FinansDialog {
    id: popup
    property int playerId: -1
    property var a: ({})

    property bool placed: false
    // The player at this computer may bid for another player's site permit
    // (rule h); its owner decides.
    readonly property var bidder: GameController.players[GameController.bankPlayer] || ({})
    readonly property bool canBid: GameController.bankPlayer >= 0 && GameController.bankPlayer !== playerId
                                   && (GameController.phase === "awaitRoll" || GameController.phase === "awaitEndTurn")
                                   && bidder.cartel !== "member" && !(bidder.cartel && popup.a.cartel)
    // The player at this computer, on their turn, may auction a kept
    // "Fängelsefri" card.
    readonly property bool canTrade: GameController.localTurn && playerId === GameController.currentPlayerId
                                     && (GameController.phase === "awaitRoll" || GameController.phase === "awaitEndTurn")
                                     && popup.a.cartel !== "member"

    PermitBidDialog { id: permitBid; parent: Overlay.overlay }

    // Clicking the shown player again closes; another player switches.
    function toggle(id) {
        if (visible && playerId === id) {
            close()
            return
        }
        playerId = id
        refresh()
        if (!placed) {
            x = (parent.width - width) / 2
            y = (parent.height - implicitHeight) / 2
            placed = true
        }
        open()
        keepInside()
    }
    function keepInside() {
        x = Math.max(0, Math.min(x, parent.width - width))
        y = Math.max(0, Math.min(y, parent.height - height))
    }
    function refresh() {
        if (playerId >= 0)
            a = GameController.assets(playerId)
    }

    // Stay inside the window when the content grows or the window shrinks.
    onHeightChanged: if (visible) keepInside()
    Connections {
        target: popup.parent
        enabled: popup.visible
        function onWidthChanged() { popup.keepInside() }
        function onHeightChanged() { popup.keepInside() }
    }

    Connections {
        target: GameController
        enabled: popup.visible
        function onStateChanged() { popup.refresh() }
        function onLanguageChanged() { popup.refresh() }
    }

    width: Math.min(460, parent ? parent.width - 40 : 460)
    height: Math.min(implicitHeight, parent ? parent.height - 40 : implicitHeight)
    centred: false
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape

    readonly property color playerColor: popup.a.marker ? GameController.markerColor(popup.a.marker) : Theme.surfaceBorder

    title: popup.a.name || ""
    subtitle: popup.a.ai ? qsTr("Assets · Computer") : qsTr("Assets")
    icon: popup.a.marker ? GameController.markerSource(popup.a.marker) : ""
    accent: popup.playerColor
    accentFrame: false
    closable: true
    draggable: true
    onDragged: keepInside()
    badge: SkillBadge {
        visible: popup.a.ai === true && (popup.a.levelRank || 0) > 0
        rank: popup.a.levelRank || 0
        label: popup.a.levelName || ""
        tint: popup.playerColor
        barHeight: 12
    }

    ScrollView {
        id: scroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: body.implicitHeight
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            id: body
            // Leave room for the scroll bar, which lies over the content.
            width: scroll.availableWidth - (scroll.ScrollBar.vertical.visible ? 14 : 0)
            spacing: 4

            Text {
                Layout.fillWidth: true
                visible: !!popup.a.cartel
                wrapMode: Text.WordWrap
                text: popup.a.cartel === "director"
                      ? qsTr("Director of the cartel: the cash, shares and bonds below are the cartel's.")
                      : qsTr("In the cartel: the director keeps this player's cash, shares and bonds.")
                font.pixelSize: 12
                font.italic: true
                color: Theme.accent
            }

            // Money
            AssetRow { label: qsTr("Cash"); value: GameController.formatMoney(popup.a.cash || 0); negative: (popup.a.cash || 0) < 0 }
            AssetRow { label: qsTr("Deposited in the bank"); value: GameController.formatMoney(popup.a.deposit || 0) }

            // Plots
            SectionHeading {
                text: qsTr("Plots (%1)").arg(popup.a.plots ? popup.a.plots.length : 0)
                total: popup.a.plots && popup.a.plots.length ? GameController.formatMoney(popup.a.plotValue || 0) : ""
            }
            Repeater {
                model: popup.a.plots || []
                AssetRow {
                    required property var modelData
                    number: modelData.number
                    label: modelData.name
                           + (modelData.building ? " · " + modelData.building : "")
                           + (modelData.mortgaged ? " · " + qsTr("mortgaged") : "")
                    value: GameController.formatMoney(modelData.price)
                }
            }
            NoneText { visible: !popup.a.plots || popup.a.plots.length === 0 }

            // Shares
            SectionHeading {
                text: qsTr("Shares")
                total: popup.a.stocks && popup.a.stocks.length ? GameController.formatMoney(popup.a.stockValue || 0) : ""
            }
            Repeater {
                model: popup.a.stocks || []
                AssetRow {
                    required property var modelData
                    indented: true
                    label: qsTr("%1 × %2, %3 (%4 % dividend)")
                           .arg(modelData.count).arg(modelData.companyName)
                           .arg(GameController.formatMoney(modelData.face)).arg(modelData.percent)
                    value: GameController.formatMoney(modelData.face * modelData.count)
                }
            }
            NoneText { visible: !popup.a.stocks || popup.a.stocks.length === 0 }

            // Bonds
            SectionHeading {
                text: qsTr("Bonds")
                total: popup.a.bonds && popup.a.bonds.length ? GameController.formatMoney(popup.a.bondValue || 0) : ""
            }
            Repeater {
                model: popup.a.bonds || []
                AssetRow {
                    required property var modelData
                    indented: true
                    label: modelData.free ? qsTr("No. %1 (free bond)").arg(modelData.number)
                                          : qsTr("No. %1").arg(modelData.number)
                    value: GameController.formatMoney(modelData.face)
                }
            }
            NoneText { visible: !popup.a.bonds || popup.a.bonds.length === 0 }

            // Site permits
            SectionHeading { text: qsTr("Site permits") }
            Repeater {
                model: popup.a.permits || []
                RowLayout {
                    required property string modelData
                    Layout.fillWidth: true
                    AssetRow {
                        indented: true
                        label: qsTr("Site permit %1").arg(parent.modelData)
                    }
                    TradeButton {
                        visible: popup.canBid
                        text: qsTr("Bid…")
                        onClicked: permitBid.bid(parent.modelData, popup.playerId)
                    }
                }
            }
            NoneText { visible: !popup.a.permits || popup.a.permits.length === 0 }

            // Ticket, kept cards
            AssetRow {
                visible: !!popup.a.vehicle
                Layout.topMargin: 10
                label: qsTr("Ticket: %1").arg(popup.a.vehicle || "")
            }
            Repeater {
                model: popup.a.cardIds || []
                RowLayout {
                    required property string modelData
                    required property int index
                    Layout.fillWidth: true
                    AssetRow {
                        label: qsTr("Card in hand: %1").arg(popup.a.cards[parent.index] || "")
                    }
                    // "Keep it or sell it to the highest bidder."
                    TradeButton {
                        text: qsTr("Auction")
                        onClicked: GameController.auctionCard(parent.modelData)
                    }
                }
            }

            // Bank loans (mortgages)
            AssetRow {
                visible: (popup.a.loans || 0) > 0
                Layout.topMargin: 10
                label: qsTr("Bank loans")
                value: "−" + GameController.formatMoney(popup.a.loans || 0)
                negative: true
            }

            AssetRow {
                visible: (popup.a.bill || 0) > 0
                label: qsTr("Bill to the bank")
                value: "−" + GameController.formatMoney(popup.a.bill || 0)
                negative: true
            }

            // Total
            Rectangle { Layout.fillWidth: true; Layout.topMargin: 10; height: 2; color: Theme.surfaceBorder }
            AssetRow {
                label: qsTr("Total")
                value: GameController.formatMoney(popup.a.total || 0)
                bold: true
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Plots and buildings at cost, shares and bonds at face value, less bank loans and bills.")
                font.pixelSize: 11
                color: Theme.surfaceTextDim
            }
        }
    }

    component SectionHeading: RowLayout {
        property alias text: heading.text
        property alias total: totalText.text
        Layout.fillWidth: true
        Layout.topMargin: 10
        Text { id: heading; Layout.fillWidth: true; font.pixelSize: 13; font.bold: true; color: Theme.surfaceTextDim }
        Text { id: totalText; font.pixelSize: 13; font.bold: true; color: Theme.surfaceText }
    }

    component TradeButton: FinansButton {
        visible: popup.canTrade
        font.pixelSize: 12
        padding: 4
        tint: Theme.arrowGreen
    }

    component AssetRow: RowLayout {
        property int number: 0
        property bool indented: number > 0
        property string label
        property string value
        property bool negative: false
        property bool bold: false
        Layout.fillWidth: true
        spacing: 8
        Text {
            visible: indented
            Layout.preferredWidth: 26
            horizontalAlignment: Text.AlignRight
            text: number > 0 ? number : ""
            font.pixelSize: 13
            font.bold: true
            color: Theme.surfaceTextDim
        }
        Text {
            Layout.fillWidth: true
            text: label
            wrapMode: Text.WordWrap
            font.pixelSize: 13
            font.bold: bold
            color: Theme.surfaceText
        }
        Text {
            text: value
            font.pixelSize: 13
            font.bold: true
            color: negative ? Theme.surfaceNegative : Theme.surfaceText
        }
    }

    component NoneText: Text {
        Layout.leftMargin: 34
        text: qsTr("None")
        font.pixelSize: 13
        font.italic: true
        color: Theme.surfaceTextDim
    }
}
