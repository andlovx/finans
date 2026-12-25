// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Square 46: the bank sells a bond to the highest bidder, who then picks it
// by number. Every player bids once, without seeing the other bids. Shown in
// turn for each player at this computer who still has to bid. Not modal:
// the side panel shows the cash, and the bank lends and buys back while
// the bids are made (rule b).
FinansDialog {
    id: popup
    readonly property int bidder: GameController.localBidder
    readonly property var p: GameController.players[bidder] || ({})
    readonly property double minimum: GameController.auctionMinimum

    // Shown once the board has shown what led to it.
    property bool ready: true
    visible: bidder >= 0 && ready
    onBidderChanged: amountField.text = ""

    width: Math.min(420, parent ? parent.width - 40 : 420)
    closePolicy: Popup.NoAutoClose
    modal: false

    // A bond from the bank (square 46), or a card a player sells.
    readonly property bool card: GameController.auctionCard.length > 0
    title: card ? qsTr("Card auction") : qsTr("Bond auction")
    subtitle: qsTr("%1, your bid").arg(popup.p.name || "")
    icon: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
    accent: popup.p.color || Theme.surfaceBorder
    accentFrame: false

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: popup.card
              ? qsTr("%1 sells the card \"%2\" to the highest bidder. Bids are secret. You have %3.")
                .arg((GameController.players[GameController.auctionSeller] || ({})).name || "")
                .arg(GameController.auctionCard)
                .arg(GameController.formatMoney(popup.p.cash || 0))
              : qsTr("The bank sells a bond to the highest bidder, who picks it by number among those the bank has: %1. Bids are secret; the lowest bid is %2. You have %3.")
                .arg(GameController.auctionBondNumbers)
                .arg(GameController.formatMoney(popup.minimum))
                .arg(GameController.formatMoney(popup.p.cash || 0))
        font.pixelSize: 14
        color: Theme.surfaceText
    }
    FinansTextField {
        id: amountField
        Layout.fillWidth: true
        focus: true
        placeholderText: qsTr("Amount")
        inputMethodHints: Qt.ImhDigitsOnly
        validator: IntValidator { bottom: 1 }
        onAccepted: if (bidButton.enabled) bidButton.clicked()
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        FinansButton {
            id: bidButton
            Layout.fillWidth: true
            text: qsTr("Bid")
            tint: Theme.arrowGreen
            readonly property double amount: Number(amountField.text)
            enabled: amountField.acceptableInput && amount >= popup.minimum && amount <= (popup.p.cash || 0)
            onClicked: GameController.placeBid(popup.bidder, amount)
        }
        FinansButton {
            Layout.fillWidth: true
            text: qsTr("Pass")
            tint: "#56606f"
            onClicked: GameController.placeBid(popup.bidder, 0)
        }
    }
}
