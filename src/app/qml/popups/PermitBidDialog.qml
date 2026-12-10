// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// A bid for another player's site permit (rule h: "the permit may be sold to
// another player"). Its owner decides whether to sell.
FinansDialog {
    id: dialog
    property string permit
    property int sellerId: -1
    readonly property var seller: GameController.players[sellerId] || ({})
    readonly property var me: GameController.players[GameController.bankPlayer] || ({})

    function bid(permitName, owner) {
        permit = permitName
        sellerId = owner
        priceField.text = ""
        open()
    }

    width: Math.min(420, parent ? parent.width - 40 : 420)
    focus: true
    closable: true
    closePolicy: Popup.CloseOnEscape
    accentFrame: false
    title: qsTr("Bid for site permit %1").arg(dialog.permit)

    Connections {
        target: GameController
        enabled: dialog.visible
        function onStateChanged() {
            if (GameController.bankPlayer < 0 || !(dialog.seller.permits || []).includes(dialog.permit))
                dialog.close()
        }
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("How much do you offer %1? %1 decides whether to sell. You have %2.")
              .arg(dialog.seller.name || "").arg(GameController.formatMoney(dialog.me.cash || 0))
        font.pixelSize: 14
        color: Theme.surfaceText
    }
    TextField {
        id: priceField
        Layout.fillWidth: true
        placeholderText: qsTr("Amount")
        inputMethodHints: Qt.ImhDigitsOnly
        validator: IntValidator { bottom: 1 }
        color: Theme.surfaceText
        placeholderTextColor: Theme.surfaceTextDim
        background: Rectangle { radius: 5; color: Theme.surfaceRaised; border.color: Theme.surfaceBorder }
        onAccepted: if (bidButton.enabled) bidButton.clicked()
    }
    FinansButton {
        id: bidButton
        Layout.fillWidth: true
        text: qsTr("Bid")
        tint: Theme.arrowGreen
        enabled: priceField.acceptableInput && Number(priceField.text) <= (dialog.me.cash || 0)
        onClicked: {
            GameController.bidForPermit(dialog.permit, dialog.sellerId, Number(priceField.text))
            dialog.close()
        }
    }
}
