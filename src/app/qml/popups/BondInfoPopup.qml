// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// All about one bond: face value, holder and what it can win in the draws
// (rule t). Opened from a bond in a player's assets or the bank; shown at
// the bottom left of the board, as the square details.
FinansDialog {
    id: card
    property string bond
    property var info: ({})
    function showBond(id) {
        bond = id
        refresh()
        open()
    }
    function refresh() { info = GameController.bondInfo(bond) }

    Connections {
        target: GameController
        enabled: card.visible
        function onStateChanged() { card.refresh() }
        function onLanguageChanged() { card.refresh() }
    }

    readonly property var prizes: (info.prizes || []).map(p => GameController.formatMoney(p))

    centred: false
    modal: false
    x: 16
    y: card.parent ? card.parent.height - (card.parent.bottomInset || 0) - height - 16 : 0
    width: 360
    title: card.info.name || ""
    subtitle: qsTr("Bond")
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
    RowLayout {
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; text: qsTr("Face value"); font.pixelSize: 13; color: Theme.surfaceText }
        Text { text: GameController.formatMoney(card.info.face || 0); font.pixelSize: 13; font.bold: true; color: Theme.surfaceText }
    }
    RowLayout {
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; text: qsTr("Held by"); font.pixelSize: 13; color: Theme.surfaceText }
        Text {
            readonly property bool held: (card.info.holderId ?? -1) >= 0
            text: held ? card.info.holder : qsTr("The bank")
            font.pixelSize: 13
            font.bold: held
            color: held ? GameController.markerColor((GameController.players[card.info.holderId] || {}).marker || "") : Theme.surfaceTextDim
        }
    }
    Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        wrapMode: Text.WordWrap
        visible: card.prizes.length === 3
        text: qsTr("In the small bond draw on square 59 the dice pick three numbers, which win %1, %2 and %3. The great draw's prizes are on its card. A winning bond goes back to the bank.")
              .arg(card.prizes[0]).arg(card.prizes[1]).arg(card.prizes[2])
        font.pixelSize: 12
        color: Theme.surfaceTextDim
    }
}
