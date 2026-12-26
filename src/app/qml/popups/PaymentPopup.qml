// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// A payment that concerns a person at this computer, and why, in its turn on
// the board after the walk or the card that led to it: what they had to pay
// for a square (rent, a tax on 44 or 51–53, the bill on 50) or a card, also
// on another player's turn (entrance when that player lands on an amusement
// nobody owns), or, `received`, what another player paid them. Payments a
// person chose, such as a ticket, are not shown, nor one that left them short
// of cash: the debt dialog (DebtPopup) tells that. It first tells the person
// what they pay or get, then each payment; it stays until they close it.
FinansDialog {
    id: popup
    // {player, cause, intro, lines: [{text, amount}], total, received}
    property var payment: ({})
    readonly property bool received: payment.received === true
    readonly property var p: GameController.players[payment.player] || ({})

    function showPayment(pay) {
        payment = pay
        open()
    }

    modal: false
    closable: true
    closePolicy: Popup.CloseOnEscape
    width: 420
    title: received ? qsTr("Payment to %1").arg(popup.p.name || "") : qsTr("Payment")
    subtitle: popup.payment.cause || ""
    icon: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
    accent: popup.p.color || Theme.surfaceBorder

    // What the person pays or gets.
    Text {
        Layout.fillWidth: true
        text: popup.payment.intro || ""
        wrapMode: Text.WordWrap
        color: popup.received ? "#8fd6a8" : Theme.surfaceNegative
        font.pixelSize: 16
        font.bold: true
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 2
        implicitHeight: 1
        color: Theme.surfaceBorder
    }
    // What each payment was for.
    Repeater {
        model: popup.payment.lines || []
        RowLayout {
            required property var modelData
            Layout.fillWidth: true
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: modelData.text
                wrapMode: Text.WordWrap
                color: Theme.surfaceText
                font.pixelSize: 14
            }
            Text {
                Layout.alignment: Qt.AlignTop
                text: GameController.formatMoney(modelData.amount)
                color: Theme.surfaceText
                font.pixelSize: 14
            }
        }
    }
    Text {
        Layout.fillWidth: true
        Layout.topMargin: 4
        visible: !popup.received
        text: qsTr("Cash left: %1").arg(GameController.formatMoney(popup.p.cash || 0))
        color: Theme.surfaceTextDim
        font.pixelSize: 13
    }

    FinansButton {
        Layout.alignment: Qt.AlignRight
        Layout.topMargin: 14
        text: qsTr("OK")
        onClicked: popup.close()
    }
}
