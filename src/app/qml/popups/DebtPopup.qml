// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// A player at this computer could not pay (rent, a tax on 51–53, a card,
// ...): the payment is made and the game waits until loans or sales to the
// bank bring the cash back above zero. It tells why the payment was made,
// as the notice dialog (NoticePopup) does, then suggests the loans and sales,
// smallest first, as the computer would take them: accept them, or go to
// the bank and choose. Back from the bank still short, it shows again.
FinansDialog {
    id: popup
    readonly property var debt: GameController.debt
    readonly property var p: debt.player !== undefined ? (GameController.players[debt.player] || ({})) : ({})
    readonly property var plan: debt.plan || []

    // Shown once the board has shown what led to it, and not over the bank.
    property bool ready: true
    property bool bankOpen: false
    signal bankRequested()
    visible: debt.player !== undefined && ready && !bankOpen

    width: Math.min(480, parent ? parent.width - 40 : 480)
    closePolicy: Popup.NoAutoClose
    // Not modal: the assets and the squares show what a loan or a sale gives up.
    modal: false

    readonly property var lines: debt.lines || []
    title: lines.length > 0 ? qsTr("Payment") : qsTr("Not enough cash")
    subtitle: lines.length > 0 ? (popup.debt.cause || "") : (popup.p.name || "")
    icon: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
    accent: popup.p.color || Theme.surfaceBorder
    accentFrame: false

    // What the person pays, then each payment.
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: popup.debt.intro || ""
        wrapMode: Text.WordWrap
        color: Theme.surfaceNegative
        font.pixelSize: 16
        font.bold: true
    }
    Repeater {
        model: popup.lines
        RowLayout {
            required property var modelData
            Layout.fillWidth: true
            spacing: 12
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: modelData.text
                    wrapMode: Text.WordWrap
                    color: Theme.surfaceText
                    font.pixelSize: 14
                }
                // How a card's charge adds up (see NoticePopup).
                Text {
                    Layout.fillWidth: true
                    visible: !!modelData.detail
                    text: modelData.detail || ""
                    wrapMode: Text.WordWrap
                    color: Theme.surfaceTextDim
                    font.pixelSize: 13
                }
            }
            Text {
                Layout.alignment: Qt.AlignTop
                text: GameController.formatMoney(modelData.amount)
                color: Theme.surfaceText
                font.pixelSize: 14
            }
        }
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 4
        visible: popup.lines.length > 0
        implicitHeight: 1
        color: Theme.surfaceBorder
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: popup.debt.text || ""
        font.pixelSize: 15
        font.bold: true
        color: popup.lines.length > 0 ? Theme.surfaceNegative : Theme.surfaceText
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("The bank suggests:")
        font.pixelSize: 14
        color: Theme.surfaceTextDim
    }
    Repeater {
        model: popup.plan
        RowLayout {
            required property var modelData
            Layout.fillWidth: true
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
    Text {
        Layout.fillWidth: true
        Layout.topMargin: 2
        wrapMode: Text.WordWrap
        // What is left once the debt is paid.
        text: qsTr("Cash afterwards: %1").arg(GameController.formatMoney((popup.debt.planTotal || 0) - (popup.debt.owed || 0)))
        font.pixelSize: 13
        color: Theme.surfaceTextDim
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 8
        spacing: 10
        FinansButton {
            Layout.fillWidth: true
            text: qsTr("Choose myself…")
            tint: Theme.buttonNeutral
            onClicked: popup.bankRequested()
        }
        FinansButton {
            Layout.fillWidth: true
            text: qsTr("Accept")
            tint: Theme.arrowGreen
            onClicked: GameController.settleDebt()
        }
    }
}
