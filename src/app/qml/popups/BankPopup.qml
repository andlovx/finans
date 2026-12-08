import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The bank, for the player whose turn it is at this computer:
// - Buy: on the bank squares 44–60 and 30, any unowned plot, traffic or
//   amusement place and any share (rule a); one bond on 59, 60 and with the
//   great draw.
// - Deposits: in the bank, after the first lap; a lap between deposit and
//   withdrawal; 10 % interest on full withdrawal (rules b and m).
// - Loans: mortgage at any time, redeem before throwing (rules b, c, n).
// - Sell: what the bank buys back, at the deed prices (rule b).
Popup {
    id: popup

    readonly property var plots: GameController.purchases.filter(o => o.kind === "plot")
    readonly property var shares: GameController.purchases.filter(o => o.kind === "stock")
    readonly property var bonds: GameController.purchases.filter(o => o.kind === "bond")
    readonly property var me: GameController.players[GameController.currentPlayerId] || ({})
    readonly property bool canBuy: GameController.purchases.length > 0
    readonly property bool canBank: GameController.canDeposit || GameController.canWithdraw

    // Open on the most useful tab.
    function show() {
        tabs.current = canBuy ? 0 : canBank ? 1 : GameController.loans.length > 0 ? 2 : 3
        amountField.text = ""
        open()
    }

    Connections {
        target: GameController
        enabled: popup.visible
        function onStateChanged() {
            if (!GameController.localTurn || (GameController.phase !== "awaitRoll" && GameController.phase !== "awaitEndTurn"))
                popup.close()
        }
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(540, parent ? parent.width - 40 : 540)
    height: Math.min(640, parent ? parent.height - 60 : 640)
    modal: true
    dim: true
    Overlay.modal: Shade {}
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        radius: 10
        color: Theme.surface
        border.color: Theme.surfaceBorder
        border.width: 3
    }

    contentItem: ColumnLayout {
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            Layout.leftMargin: 16
            Layout.rightMargin: 6
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Bank")
                    color: Theme.surfaceText
                    font.pixelSize: 19
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Cash: %1 · Deposited: %2").arg(GameController.formatMoney(popup.me.cash || 0))
                                                         .arg(GameController.formatMoney(popup.me.deposit || 0))
                    color: Theme.surfaceTextDim
                    font.pixelSize: 13
                }
            }
            ToolButton {
                text: "✕"
                palette.buttonText: Theme.surfaceText
                font.pixelSize: 16
                onClicked: popup.close()
                Accessible.name: qsTr("Close")
            }
        }

        // Tabs
        RowLayout {
            id: tabs
            property int current: 0
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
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
                        enabled: modelData.affordable
                        action: qsTr("Buy")
                        onTriggered: GameController.buyProperty(modelData.square)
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
                        enabled: modelData.affordable
                        action: qsTr("Buy")
                        onTriggered: GameController.buyStock(modelData.stock)
                    }
                }
                Heading { text: qsTr("Bonds (one)"); visible: popup.bonds.length > 0 }
                Repeater {
                    model: popup.bonds
                    OfferRow {
                        required property var modelData
                        name: modelData.name
                        price: modelData.price
                        enabled: modelData.affordable
                        action: qsTr("Buy")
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
                    TextField {
                        id: amountField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Amount")
                        inputMethodHints: Qt.ImhDigitsOnly
                        validator: IntValidator { bottom: 1 }
                        color: Theme.surfaceText
                        placeholderTextColor: Theme.surfaceTextDim
                        background: Rectangle { radius: 5; color: Theme.surfaceRaised; border.color: Theme.surfaceBorder }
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
                        detail: qsTr("No rent while mortgaged")
                        price: modelData.price
                        action: qsTr("Borrow")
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
                        price: modelData.price
                        enabled: modelData.affordable
                        action: qsTr("Repay")
                        onTriggered: GameController.redeem(modelData.square)
                    }
                }
                Note {
                    text: qsTr("House and shop plots, and houses, can be mortgaged at any time; see the deeds. A mortgage is repaid before you throw.")
                }
            }

            // Sell
            Page {
                Repeater {
                    model: GameController.sales
                    OfferRow {
                        required property var modelData
                        number: modelData.square
                        name: modelData.name
                        detail: modelData.kind === "sellPlot" ? qsTr("Any loan is repaid from the price") : ""
                        price: modelData.price
                        action: qsTr("Sell")
                        onTriggered: modelData.kind === "sellStock" ? GameController.sellStock(modelData.stock)
                                                                     : GameController.sellPlot(modelData.square)
                    }
                }
                Note {
                    text: GameController.sales.length > 0
                          ? qsTr("The bank buys back at the prices on the deeds and shares. Residential plots are not bought back.")
                          : qsTr("You own nothing the bank buys back.")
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
            width: page.availableWidth - 32
            x: 16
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
        disabledColor: Theme.surfaceRaised
        disabledTextColor: Theme.surfaceTextDim
    }

    component OfferRow: RowLayout {
        id: row
        property int number: 0
        property string name
        property string detail
        property double price
        property string action
        signal triggered()
        Layout.fillWidth: true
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
        Text {
            text: GameController.formatMoney(row.price)
            font.pixelSize: 14
            font.bold: true
            color: row.enabled ? Theme.surfaceText : Theme.surfaceTextDim
        }
        ActionButton {
            text: row.action
            enabled: row.enabled
            onClicked: row.triggered()
            Layout.preferredWidth: 76
        }
    }
}
