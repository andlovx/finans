// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// A player at this computer could not pay (rent, a tax on 51–53, a card,
// ...): the payment is made and the game waits until loans or sales to the
// bank bring the cash back above zero. This suggests the loans and sales,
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

    title: qsTr("Not enough cash")
    subtitle: popup.p.name || ""
    icon: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
    accent: popup.p.color || Theme.surfaceBorder
    accentFrame: false

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: popup.debt.text || ""
        font.pixelSize: 15
        font.bold: true
        color: Theme.surfaceText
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
