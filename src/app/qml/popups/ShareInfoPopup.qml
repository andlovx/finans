// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// All about one company's shares: each certificate with its face value,
// dividend, buy-back price and holder, and the plots the shares count for
// (rule s). Opened from a share in a player's assets or the bank; shown at
// the bottom left of the board, as the square details.
FinansDialog {
    id: card
    property string company
    property var info: ({})
    function showShare(companyOrStock) {
        company = companyOrStock
        refresh()
        open()
    }
    function refresh() { info = GameController.shareInfo(company) }

    Connections {
        target: GameController
        enabled: card.visible
        function onStateChanged() { card.refresh() }
        function onLanguageChanged() { card.refresh() }
    }

    centred: false
    modal: false
    x: 16
    y: card.parent ? card.parent.height - (card.parent.bottomInset || 0) - height - 16 : 0
    width: 380
    title: card.info.name || ""
    subtitle: card.info.free ? qsTr("Free share") : qsTr("Shares")
    closable: true

    Text {
        Layout.fillWidth: true
        visible: !!card.info.text
        text: card.info.text || ""
        wrapMode: Text.WordWrap
        font.pixelSize: 13
        font.italic: true
        color: Theme.surfaceText
    }

    // One certificate each.
    Repeater {
        model: card.info.certificates || []
        ColumnLayout {
            required property var modelData
            Layout.fillWidth: true
            Layout.topMargin: 6
            spacing: 1
            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: GameController.formatMoney(modelData.face)
                    font.pixelSize: 14
                    font.bold: true
                    color: Theme.surfaceText
                }
                Text {
                    text: modelData.holderId >= 0 ? modelData.holder : qsTr("The bank")
                    font.pixelSize: 13
                    font.bold: modelData.holderId >= 0
                    color: modelData.holderId >= 0 ? GameController.markerColor((GameController.players[modelData.holderId] || {}).marker || "")
                                                   : Theme.surfaceTextDim
                }
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: [qsTr("Dividend %1 %: %2").arg(modelData.percent).arg(GameController.formatMoney(modelData.dividend)),
                       modelData.buyBack >= 0 ? qsTr("bought back for %1").arg(GameController.formatMoney(modelData.buyBack))
                                              : qsTr("not bought back")].join(" · ")
                font.pixelSize: 12
                color: Theme.surfaceTextDim
            }
        }
    }

    // The plots the shares count for.
    Text {
        Layout.topMargin: 10
        visible: (card.info.squares || []).length > 0
        text: qsTr("Counts for")
        font.pixelSize: 13
        font.bold: true
        color: Theme.surfaceTextDim
    }
    Repeater {
        model: card.info.squares || []
        RowLayout {
            required property var modelData
            Layout.fillWidth: true
            spacing: 8
            Text {
                Layout.preferredWidth: 26
                horizontalAlignment: Text.AlignRight
                text: modelData.number
                font.pixelSize: 13
                font.bold: true
                color: Theme.surfaceTextDim
            }
            Text { Layout.fillWidth: true; text: modelData.name; font.pixelSize: 13; color: Theme.surfaceText }
        }
    }
    Text {
        Layout.fillWidth: true
        Layout.topMargin: 6
        wrapMode: Text.WordWrap
        text: (card.info.squares || []).length > 0
              ? qsTr("Each share takes %1 % off the rent its holder pays on these plots when they are built. The bank pays the dividend on square 60.").arg(card.info.discount || 0)
              : qsTr("The bank pays the dividend on square 60.")
        font.pixelSize: 12
        color: Theme.surfaceTextDim
    }
}
