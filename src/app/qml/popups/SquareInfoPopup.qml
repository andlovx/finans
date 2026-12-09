// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// What a square is, its price and owner: shown at the bottom left of the
// board when a square is clicked.
FinansDialog {
    id: squareInfo
    property var sq: ({})
    function showSquare(n) {
        sq = GameController.square(n)
        open()
    }
    centred: false
    modal: false
    x: 16
    y: squareInfo.parent ? squareInfo.parent.height - height - 16 : 0
    width: 320
    title: squareInfo.sq.name || ""
    subtitle: qsTr("Square %1").arg(squareInfo.sq.number)
    closable: true

    Text { Layout.fillWidth: true; visible: (squareInfo.sq.note || "").length > 0; text: squareInfo.sq.note || ""; wrapMode: Text.WordWrap; color: Theme.surfaceText }
    Text { visible: squareInfo.sq.price > 0; text: qsTr("Price: %1").arg(GameController.formatMoney(squareInfo.sq.price || 0)); color: Theme.surfaceText }
    Text {
        readonly property var owner: GameController.owners[squareInfo.sq.number]
        visible: owner !== undefined
        text: owner !== undefined && GameController.players[owner] ? qsTr("Owner: %1").arg(GameController.players[owner].name) : ""
        color: Theme.surfaceText
    }
    Text { Layout.fillWidth: true; visible: squareInfo.sq.verified === false; text: qsTr("(Rule text not yet verified)"); wrapMode: Text.WordWrap; font.italic: true; color: Theme.surfaceNegative }
}
