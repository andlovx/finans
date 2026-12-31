// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// What happened to a player that they did not choose, and why, in its turn on
// the board after the walk or the card that led to it: what a square or a
// card made them pay (rent, a tax on 44 or 51–53, the bill on 50, ...), also
// on another player's turn; what they were paid, by another player or the
// bank (dividends, interest); what they got (a share, a site permit, a bond,
// the inherited plot), gave back to the bank or lost; prison; and what a
// computer player, or a person elsewhere, bought and built. Payments a
// player chose, such as a ticket, are not shown, nor one that left a person
// here short of cash: the debt dialog (DebtPopup) tells that. It first tells
// what happens, then each part. For a person at this computer (`confirm`) it
// stays until they close it; for anyone else, only told on their own turn,
// it closes by itself.
FinansDialog {
    id: popup
    // {player, kind, you, title, cause, intro, lines: [{text, amount, detail}], total,
    // cashLeft (-1: not known, then the cash shown now)}
    property var notice: ({})
    property bool confirm: false
    readonly property string kind: notice.kind || ""
    readonly property bool good: kind === "received" || kind === "gained"
    readonly property bool bad: kind === "paid" || kind === "lost" || kind === "prison"
    readonly property var p: GameController.players[notice.player] || ({})
    // A list of things (bought, built, got, given back, lost): the things
    // are what matters, after a short lead-in ("Dator 2 buys:"); several
    // with prices end in their total. Otherwise the sentence tells what
    // happened (a payment and why, prison) and the lines are its parts.
    readonly property bool list: ["bought", "built", "gained", "returned", "lost"].includes(kind)
    readonly property var lines: notice.lines || []

    function showNotice(n) {
        notice = n
        open()
        if (!confirm)
            closeTimer.restart()
    }
    Timer { id: closeTimer; interval: 2000; onTriggered: popup.close() }
    onClosed: closeTimer.stop()

    modal: false
    closable: true
    closePolicy: popup.confirm ? Popup.CloseOnEscape : Popup.CloseOnPressOutside | Popup.CloseOnEscape
    width: 420
    title: popup.notice.title || ""
    subtitle: popup.notice.cause || ""
    icon: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
    accent: popup.p.color || Theme.surfaceBorder

    // What happens to the player, or the lead-in to the list.
    Text {
        Layout.fillWidth: true
        text: popup.notice.intro || ""
        wrapMode: Text.WordWrap
        color: popup.list ? Theme.surfaceTextDim
                          : popup.good ? "#8fd6a8" : popup.bad ? Theme.surfaceNegative : Theme.surfaceText
        font.pixelSize: popup.list ? 14 : 16
        font.bold: !popup.list
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 2
        implicitHeight: 1
        color: Theme.surfaceBorder
        visible: !popup.list && popup.lines.length > 0
    }
    // Each part: what a payment was for, or what came or went.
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
                    color: !popup.list ? Theme.surfaceText
                                       : popup.good ? "#8fd6a8" : popup.bad ? Theme.surfaceNegative : Theme.surfaceText
                    font.pixelSize: popup.list ? 16 : 14
                    font.bold: popup.list
                }
                // How a card's charge adds up: "Houses: 3 × 2 000 kr".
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
                visible: modelData.amount !== 0 // a discount is negative
                text: GameController.formatMoney(modelData.amount)
                color: Theme.surfaceText
                font.pixelSize: popup.list ? 16 : 14
                font.bold: popup.list
            }
        }
    }
    // Several things with prices: what they cost together.
    Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 2
        implicitHeight: 1
        color: Theme.surfaceBorder
        visible: total.visible
    }
    RowLayout {
        id: total
        Layout.fillWidth: true
        visible: popup.list && popup.lines.length > 1 && (popup.notice.total || 0) > 0
        Text {
            Layout.fillWidth: true
            text: qsTr("Total")
            color: Theme.surfaceText
            font.pixelSize: 14
        }
        Text {
            text: GameController.formatMoney(popup.notice.total || 0)
            color: Theme.surfaceText
            font.pixelSize: 14
            font.bold: true
        }
    }
    Text {
        Layout.fillWidth: true
        Layout.topMargin: 4
        visible: popup.kind === "paid"
        // Shown before the board catches up: the cash after the payment.
        text: qsTr("Cash left: %1").arg(GameController.formatMoney(
                  popup.notice.cashLeft !== undefined && popup.notice.cashLeft >= 0 ? popup.notice.cashLeft
                                                                                     : (popup.p.cash || 0)))
        color: Theme.surfaceTextDim
        font.pixelSize: 13
    }

    FinansButton {
        Layout.alignment: Qt.AlignRight
        Layout.topMargin: 14
        visible: popup.confirm
        text: qsTr("OK")
        onClicked: popup.close()
    }
}
