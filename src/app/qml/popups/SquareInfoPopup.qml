// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// What a square is, all its deed says and how it stands (SquareFacts):
// shown at the bottom left of the board when a square is clicked, above
// the status bar.
FinansDialog {
    id: squareInfo
    property var sq: ({})
    // Open, another square fading over the one shown.
    function showSquare(n) {
        if (showing && sq.number !== n) {
            swap(() => sq = GameController.square(n))
            return
        }
        sq = GameController.square(n)
        open()
    }
    centred: false
    modal: false
    x: 16
    y: squareInfo.parent ? squareInfo.parent.height - (squareInfo.parent.bottomInset || 0) - height - 16 : 0
    width: 360
    title: squareInfo.sq.number > 0 ? squareInfo.sq.name || qsTr("Empty square") : ""
    subtitle: qsTr("Square %1").arg(squareInfo.sq.number)
    closable: true

    SquareFacts {
        Layout.fillWidth: true
        number: squareInfo.sq.number || 0
    }
    Text { Layout.fillWidth: true; visible: squareInfo.sq.verified === false; text: qsTr("(Rule text not yet verified)"); wrapMode: Text.WordWrap; font.italic: true; color: Theme.surfaceNegative }
}
