// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The bank, for the player whose turn it is at this computer, or out of turn
// for loans and sales only:
// - Buy: on the bank squares 44–60 and 30, any unowned plot, traffic or
//   amusement place and any share (rule a); one bond on 59, 60 and with the
//   great draw.
// - Deposits: in the bank, after the first lap; a lap between deposit and
//   withdrawal; 10 % interest on full withdrawal (rules b and m).
// - Loans: mortgage at any time, also out of turn, but not what was bought
//   or built this turn (house rule, see docs/RULES.md); redeem before
//   throwing or on square 45 before prison (rules b, c, i, n).
// - Sell: what the bank buys back, at the deed prices, at any time (rule b).
// Each deal shows in a receipt at the bottom, newest first, with what it
// did to the cash, which shows the change beside it for a moment too. A
// purchase there can be undone until the throw, while nothing was done with
// it (house rule, see docs/RULES.md): the bank pays back what it cost.
// Not modal, and can be dragged by its header, like a player's assets
// (PlayerAssetsPopup): the two open side by side, or on a phone one on top
// of the other in one frame (SidePanel).
FinansDialog {
    id: popup

    readonly property var plots: GameController.purchases.filter(o => o.kind === "plot")
    readonly property var shares: GameController.purchases.filter(o => o.kind === "stock")
    readonly property var plotSales: GameController.sales.filter(o => o.kind === "sellPlot")
    readonly property var shareSales: GameController.sales.filter(o => o.kind === "sellStock")
    readonly property var bonds: GameController.purchases.filter(o => o.kind === "bond")
    readonly property var me: GameController.players[GameController.bankPlayer] || ({})
    readonly property bool canBuy: GameController.purchases.length > 0
    // Short of cash after a payment (DebtPopup): loans and sales only.
    readonly property bool inDebt: GameController.debt.player !== undefined

    // A purchase: asked first when it uses a site permit not yet used this
    // turn (rule h).
    function startBuy(o) {
        if (o.permit && !o.permitInUse)
            permitConfirm.ask(o)
        else
            finishBuy(o)
    }
    function finishBuy(o) {
        if (o.kind === "stock")
            GameController.buyStock(o.stock)
        else
            GameController.buyProperty(o.square)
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
            text: qsTr("Do you want to use site permit %1 to buy %2? It goes back to the bank when your turn ends, and until then it covers every purchase.")
                  .arg(permitConfirm.offer.permit || "")
                  .arg(permitConfirm.offer.kind === "stock" ? (permitConfirm.offer.name || "")
                                                            : GameController.squareLabel(permitConfirm.offer.square || 0))
            font.pixelSize: 14
            color: Theme.surfaceText
        }
        onAccepted: popup.finishBuy(offer)
    }

    // A plot, share or bond clicked: show its card (BoardView.showDetails()).
    signal detailsRequested(string kind, var key)
    readonly property bool canBank: GameController.canDeposit || GameController.canWithdraw

    // On a phone: the place and size it shares with a player's assets, which one
    // of them at a time shows in (SidePanel). Empty elsewhere.
    property rect frame: Qt.rect(0, 0, 0, 0)
    readonly property bool framed: frame.width > 0
    onFrameChanged: if (visible) keepInside()
    // The other one is on top in the frame: this one keeps its state, unseen.
    property bool covered: false
    Binding { target: popup.contentItem; property: "visible"; value: !popup.covered }
    Binding { target: popup.background; property: "visible"; value: !popup.covered }

    // Open on the most useful tab.
    function show() {
        tabs.current = inDebt ? (GameController.loans.length > 0 ? 2 : 3)
                     : canBuy ? 0 : canBank ? 1 : GameController.loans.length > 0 ? 2 : 3
        amountField.text = ""
        receipt.clear()
        // In the middle, unless it is open already: it stays where it is
        // (beside a player's assets, say).
        if (!showing) {
            x = (parent.width - width) / 2
            y = (parent.height - height) / 2
        }
        keepInside()
        open()
    }
    function keepInside() {
        if (framed) {
            x = frame.x
            y = frame.y
            return
        }
        x = Math.max(0, Math.min(x, parent.width - width))
        y = Math.max(0, Math.min(y, parent.height - height))
    }
    // Stay inside the window when it shrinks.
    Connections {
        target: popup.parent
        enabled: popup.visible
        function onWidthChanged() { popup.keepInside() }
        function onHeightChanged() { popup.keepInside() }
    }

    // This visit's deals: {what, change, key (a purchase's), undone}.
    ListModel { id: receipt }

    Connections {
        target: GameController
        enabled: popup.visible
        function onBankDeal(playerId, what, change, key) {
            if (playerId !== GameController.bankPlayer)
                return
            receipt.insert(0, {what: what, change: change, key: key, undone: false})
            cashChange.show(change)
        }
        function onPurchaseUndone(playerId, key, refund) {
            if (playerId !== GameController.bankPlayer)
                return
            for (let i = 0; i < receipt.count; ++i) {
                if (receipt.get(i).key === key && !receipt.get(i).undone) {
                    receipt.setProperty(i, "undone", true)
                    break
                }
            }
            cashChange.show(refund)
        }
    }

    Connections {
        target: GameController
        enabled: popup.visible
        function onStateChanged() {
            // Out of turn it stays open: loans and sales at any time (rule b).
            if (popup.inDebt)
                return
            if (GameController.bankPlayer < 0 || popup.me.cartel === "member"
                    || (GameController.localTurn && GameController.phase !== "awaitRoll" && GameController.phase !== "awaitEndTurn"
                        && GameController.phase !== "awaitBids"))
                popup.close()
        }
    }

    width: framed ? frame.width : Math.min(540, parent ? parent.width - 40 : 540)
    height: framed ? frame.height : Math.min(640, parent ? parent.height - 60 : 640)
    centred: false
    modal: false
    draggable: !framed
    onDragged: keepInside()
    focus: true
    closePolicy: Popup.CloseOnEscape

    title: qsTr("Bank")
    subtitle: qsTr("Cash: %1 · Deposited: %2").arg(GameController.formatMoney(popup.me.cash || 0))
                                             .arg(GameController.formatMoney(popup.me.deposit || 0))
    closable: true
    // The last change to the cash, fading away.
    badge: Text {
        id: cashChange
        function show(change) {
            text = (change > 0 ? "+" : "−") + GameController.formatMoney(Math.abs(change))
            color = change > 0 ? popup.gainColour : Theme.surfaceNegative
            fade.restart()
        }
        opacity: 0
        font.pixelSize: 13
        font.bold: true
        SequentialAnimation {
            id: fade
            NumberAnimation { target: cashChange; property: "opacity"; to: 1; duration: 120 }
            PauseAnimation { duration: 2500 }
            NumberAnimation { target: cashChange; property: "opacity"; to: 0; duration: 600 }
        }
    }
    readonly property color gainColour: "#8fd6a8"

    // What is still to raise.
    Text {
        Layout.fillWidth: true
        Layout.bottomMargin: 6
        visible: popup.inDebt
        wrapMode: Text.WordWrap
        text: qsTr("%1 short: take loans or sell until your cash is above zero again.")
                  .arg(GameController.formatMoney(GameController.debt.owed || 0))
        font.pixelSize: 14
        font.bold: true
        color: Theme.surfaceNegative
    }

    // Tabs
    RowLayout {
        id: tabs
        property int current: 0
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: [qsTr("Buy"), qsTr("Deposits"), qsTr("Loans"), qsTr("Sell")]
            Rectangle {
                required property string modelData
                required property int index
                readonly property bool selected: tabs.current === index
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                radius: 5
                color: selected ? Theme.surfaceSelected : tabMouse.containsMouse ? Theme.surfaceHover : Theme.surfaceRaised
                border.color: selected ? Theme.accent : Theme.surfaceBorder
                Text {
                    anchors.centerIn: parent
                    text: parent.modelData
                    font.pixelSize: 14
                    font.bold: parent.selected
                    color: Theme.surfaceText
                }
                MouseArea {
                    id: tabMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: tabs.current = parent.index
                }
            }
        }
    }

    StackLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.topMargin: 6
        currentIndex: tabs.current

        // Buy
        Page {
            Heading { text: qsTr("Plots and places"); visible: popup.plots.length > 0 }
            Repeater {
                model: popup.plots
                OfferRow {
                    required property var modelData
                    number: modelData.square
                    name: modelData.name
                    detail: modelData.detail || ""
                    price: modelData.price
                    available: modelData.affordable
                    action: qsTr("Buy")
                    permit: modelData.permit || ""
                    permitInUse: modelData.permitInUse === true
                    infoKind: "square"
                    infoKey: modelData.square
                    onTriggered: popup.startBuy(modelData)
                }
            }
            Heading { text: qsTr("Shares"); visible: popup.shares.length > 0 }
            Repeater {
                model: popup.shares
                OfferRow {
                    required property var modelData
                    name: modelData.name
                    detail: modelData.detail || ""
                    price: modelData.price
                    available: modelData.affordable
                    action: qsTr("Buy")
                    permit: modelData.permit || ""
                    permitInUse: modelData.permitInUse === true
                    infoKind: "share"
                    infoKey: modelData.stock
                    onTriggered: popup.startBuy(modelData)
                }
            }
            Heading { text: qsTr("Bonds (one)"); visible: popup.bonds.length > 0 }
            Repeater {
                model: popup.bonds
                OfferRow {
                    required property var modelData
                    name: modelData.name
                    price: modelData.price
                    available: modelData.affordable
                    action: qsTr("Buy")
                    infoKind: "bond"
                    infoKey: modelData.bond
                    onTriggered: GameController.buyBond(modelData.bond)
                }
            }
            Note {
                visible: !popup.canBuy
                text: qsTr("Plots, places and shares are bought on the bank squares 44–60 and on square 30, before throwing. Bonds are bought on squares 59 and 60.")
            }
        }

        // Deposits
        Page {
            Note {
                text: qsTr("Money can be deposited after the first lap, in the bank (squares 44–60) or the branch (square 30). A full lap must pass between a deposit and a withdrawal. Interest of 10 % is paid when everything is withdrawn, and on square 60.")
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                spacing: 8
                visible: GameController.canDeposit || GameController.canWithdraw
                FinansTextField {
                    id: amountField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Amount")
                    inputMethodHints: Qt.ImhDigitsOnly
                    validator: IntValidator { bottom: 1 }
                }
                ActionButton {
                    text: qsTr("Deposit")
                    enabled: GameController.canDeposit && amountField.acceptableInput
                             && Number(amountField.text) <= (popup.me.cash || 0)
                    onClicked: GameController.deposit(Number(amountField.text))
                }
                ActionButton {
                    text: qsTr("Withdraw")
                    enabled: GameController.canWithdraw && amountField.acceptableInput
                             && Number(amountField.text) <= (popup.me.deposit || 0)
                    onClicked: GameController.withdraw(Number(amountField.text))
                }
            }
            ActionButton {
                Layout.topMargin: 4
                visible: GameController.canWithdraw
                text: qsTr("Withdraw everything, with %1 interest")
                      .arg(GameController.formatMoney(Math.floor((popup.me.deposit || 0) / 10)))
                onClicked: GameController.withdraw(popup.me.deposit || 0)
            }
            Note {
                visible: !GameController.canDeposit && !GameController.canWithdraw
                text: qsTr("You cannot deposit or withdraw here and now.")
            }
        }

        // Loans
        Page {
            Heading { text: qsTr("Mortgage"); visible: mortgageRows.count > 0 }
            Repeater {
                id: mortgageRows
                model: GameController.loans.filter(o => o.kind === "mortgage")
                OfferRow {
                    required property var modelData
                    number: modelData.square
                    name: modelData.name
                    // What the plot earns, and that a loan stops it.
                    detail: [modelData.income, qsTr("No rent while mortgaged")].filter(t => t).join(" · ")
                    price: modelData.price
                    action: qsTr("Borrow")
                    infoKind: "square"
                    infoKey: modelData.square
                    onTriggered: GameController.mortgage(modelData.square)
                }
            }
            Heading { text: qsTr("Redeem"); visible: redeemRows.count > 0 }
            Repeater {
                id: redeemRows
                model: GameController.loans.filter(o => o.kind === "redeem")
                OfferRow {
                    required property var modelData
                    number: modelData.square
                    name: modelData.name
                    detail: modelData.income || ""
                    price: modelData.price
                    available: modelData.affordable
                    action: qsTr("Repay")
                    infoKind: "square"
                    infoKey: modelData.square
                    onTriggered: GameController.redeem(modelData.square)
                }
            }
            Note {
                text: qsTr("House and shop plots, and houses, can be mortgaged at any time (see the deeds), but not in the turn they were bought or built. A mortgage is repaid before you throw.")
            }
        }

        // Sell: plots and places, then shares, as in the Buy tab.
        Page {
            Heading { text: qsTr("Plots and places"); visible: popup.plotSales.length > 0 }
            Repeater {
                model: popup.plotSales
                OfferRow {
                    required property var modelData
                    number: modelData.square
                    name: modelData.name
                    // What is given up, and what happens to a loan.
                    detail: [modelData.income, qsTr("Any loan is repaid from the price")].filter(t => t).join(" · ")
                    price: modelData.price
                    action: qsTr("Sell")
                    infoKind: "square"
                    infoKey: modelData.square
                    onTriggered: GameController.sellPlot(modelData.square)
                }
            }
            Heading { text: qsTr("Shares"); visible: popup.shareSales.length > 0 }
            Repeater {
                model: popup.shareSales
                OfferRow {
                    required property var modelData
                    name: modelData.name
                    // The dividend rate and the dividend given up.
                    detail: modelData.income
                    price: modelData.price
                    action: qsTr("Sell")
                    infoKind: "share"
                    infoKey: modelData.stock
                    onTriggered: GameController.sellStock(modelData.stock)
                }
            }
            Note {
                text: GameController.sales.length > 0
                      ? qsTr("The bank buys back at the prices on the deeds and shares. Residential plots are not bought back.")
                      : qsTr("You own nothing the bank buys back.")
            }
        }
    }

    // The receipt: this visit's deals, newest first.
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        visible: receipt.count > 0
        spacing: 2
        Rectangle {
            Layout.fillWidth: true
            Layout.bottomMargin: 4
            height: 1
            color: Theme.surfaceBorder
        }
        Heading { Layout.topMargin: 0; text: qsTr("Done this visit") }
        Repeater {
            model: receipt
            RowLayout {
                id: line
                required property string what
                required property double change
                required property string key
                required property bool undone
                required property int index
                readonly property bool canUndo: !undone && key !== "" && GameController.undoable.indexOf(key) >= 0
                // The newest three; the rest are in the game's events.
                visible: index < 3
                Layout.fillWidth: true
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    text: line.undone ? qsTr("↶ %1 (undone)").arg(line.what) : "✓ " + line.what
                    elide: Text.ElideRight
                    font.pixelSize: 13
                    font.bold: line.index === 0 && !line.undone
                    font.strikeout: line.undone
                    color: line.index === 0 && !line.undone ? Theme.surfaceText : Theme.surfaceTextDim
                }
                Text {
                    text: (line.change > 0 ? "+" : "−") + GameController.formatMoney(Math.abs(line.change))
                    font.pixelSize: 13
                    font.bold: true
                    font.strikeout: line.undone
                    color: line.undone ? Theme.surfaceTextDim : line.change > 0 ? popup.gainColour : Theme.surfaceNegative
                    opacity: line.index === 0 || line.undone ? 1 : 0.7
                }
                // Small and quiet, at the end of the row: kept in its place
                // (hidden, not removed) so that the amounts stay in a column.
                FinansButton {
                    opacity: line.canUndo ? 1 : 0
                    enabled: line.canUndo
                    text: qsTr("Undo")
                    font.pixelSize: 12
                    font.bold: false
                    padding: 2
                    tint: Theme.surfaceRaised
                    hoverTint: Theme.surfaceHover
                    Layout.preferredHeight: 24
                    Layout.preferredWidth: contentItem.implicitWidth + 20
                    onClicked: GameController.undoPurchase(line.key)
                }
            }
        }
    }

    // A scrolling column for one tab.
    component Page: ScrollView {
        id: page
        default property alias content: column.data
        contentWidth: availableWidth
        clip: true
        ColumnLayout {
            id: column
            // Leave room for the scroll bar, which lies over the content.
            width: page.availableWidth - (page.ScrollBar.vertical.visible ? 14 : 0)
            spacing: 4
        }
    }

    component Heading: Text {
        Layout.topMargin: 8
        font.pixelSize: 13
        font.bold: true
        color: Theme.surfaceTextDim
    }

    component Note: Text {
        Layout.fillWidth: true
        Layout.topMargin: 10
        Layout.bottomMargin: 10
        wrapMode: Text.WordWrap
        font.pixelSize: 13
        color: Theme.surfaceTextDim
    }

    component ActionButton: FinansButton {
        font.pixelSize: 13
        padding: 6
        tint: Theme.arrowGreen
    }

    // An offer: number and name (click for the plot's, share's or bond's
    // card), what it costs and the action, which needs `available`.
    component OfferRow: RowLayout {
        id: row
        property int number: 0
        property string name
        property string detail
        property double price
        property string action
        property bool available: true
        // The site permit it uses, if any (rule h).
        property string permit
        property bool permitInUse: false
        property string infoKind // see BoardView.showDetails()
        property var infoKey
        signal triggered()
        Layout.fillWidth: true
        spacing: 8
        Item {
            Layout.fillWidth: true
            implicitHeight: nameRow.implicitHeight + 4
            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: -4
                radius: 4
                color: Theme.surfaceHover
                visible: nameMouse.containsMouse
            }
            MouseArea {
                id: nameMouse
                anchors.fill: parent
                enabled: row.infoKind.length > 0
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: popup.detailsRequested(row.infoKind, row.infoKey)
            }
            RowLayout {
                id: nameRow
                anchors.fill: parent
                spacing: 8
                Text {
                    Layout.preferredWidth: 22
                    horizontalAlignment: Text.AlignRight
                    text: row.number > 0 ? row.number : ""
                    font.pixelSize: 13
                    font.bold: true
                    color: Theme.surfaceTextDim
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text { Layout.fillWidth: true; text: row.name; elide: Text.ElideRight; font.pixelSize: 14; font.bold: true; color: Theme.surfaceText }
                    Text { Layout.fillWidth: true; visible: row.detail.length > 0; text: row.detail; elide: Text.ElideRight; font.pixelSize: 12; color: Theme.surfaceTextDim }
                }
            }
        }
        PermitBadge {
            permit: row.permit
            inUse: row.permitInUse
        }
        Text {
            // A fixed width, so that the permits line up.
            Layout.preferredWidth: 96
            horizontalAlignment: Text.AlignRight
            text: GameController.formatMoney(row.price)
            font.pixelSize: 14
            font.bold: true
            color: row.available ? Theme.surfaceText : Theme.surfaceTextDim
        }
        ActionButton {
            text: row.action
            enabled: row.available
            onClicked: row.triggered()
            Layout.preferredWidth: 76
        }
    }
}
