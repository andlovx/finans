// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The gratuity on entering the bank (rule o), in its turn on the board
// after the walk: the extra throw rolls, then what it pays, 1 000 kr a pip,
// with "Goda tider" adding 5 000 kr and "Dåliga tider" counting the lowest
// die only. Closes by itself after a while, or, for a person at this
// computer (`confirm`), when OK is pressed; or when clicked away.
FinansDialog {
    id: popup
    property var gratuity: ({})
    property bool confirm: false
    readonly property var p: GameController.players[gratuity.player] || ({})
    readonly property var thrown: gratuity.dice || []
    readonly property int pips: {
        if (thrown.length === 0)
            return 0
        return gratuity.lowestDieOnly ? Math.min(...thrown) : thrown.reduce((a, b) => a + b, 0)
    }
    readonly property real perPip: pips > 0 ? ((gratuity.amount || 0) - (gratuity.bonus || 0)) / pips : 0

    function showGratuity(g) {
        gratuity = g
        open()
        dice.roll(g.dice || [1, 1])
        shownAt = Date.now()
        closeTimer.interval = 6000
        if (!confirm)
            closeTimer.restart()
    }
    // Something else waits to be shown: close soon, once read for a moment.
    property double shownAt: 0
    function hurry() {
        if (!visible || confirm)
            return
        closeTimer.interval = Math.max(1, 3000 - (Date.now() - shownAt))
        closeTimer.restart()
    }
    Timer { id: closeTimer; interval: 6000; onTriggered: popup.close() }

    modal: false
    closable: true
    closePolicy: Popup.CloseOnPressOutside | Popup.CloseOnEscape
    width: 380
    title: qsTr("Gratuity")
    // To a person here (`confirm`): "you".
    subtitle: popup.confirm ? qsTr("You enter the bank") : qsTr("%1 enters the bank").arg(popup.p.name || "")
    icon: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
    accent: popup.p.color || Theme.surfaceBorder

    DiceView {
        id: dice
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 4
        Layout.bottomMargin: 10
        dieSize: 44
    }

    // What the throw pays, once the dice have stopped.
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 6
        opacity: dice.rolling ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: 250 } }

        Text {
            Layout.fillWidth: true
            visible: popup.gratuity.lowestDieOnly === true
            text: qsTr("Bad times: only the lowest die counts.")
            color: Theme.surfaceTextDim
            font.pixelSize: 14
            wrapMode: Text.WordWrap
        }
        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: popup.pips === 1 ? qsTr("1 pip × %1").arg(GameController.formatMoney(popup.perPip))
                                       : qsTr("%1 pips × %2").arg(popup.pips).arg(GameController.formatMoney(popup.perPip))
                color: Theme.surfaceText
                font.pixelSize: 15
            }
            Text {
                text: GameController.formatMoney(popup.pips * popup.perPip)
                color: Theme.surfaceText
                font.pixelSize: 15
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: (popup.gratuity.bonus || 0) > 0
            Text {
                Layout.fillWidth: true
                text: qsTr("Good times")
                color: Theme.surfaceText
                font.pixelSize: 15
            }
            Text {
                text: "+ " + GameController.formatMoney(popup.gratuity.bonus || 0)
                color: Theme.surfaceText
                font.pixelSize: 15
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: Theme.surfaceBorder
        }
        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: popup.confirm ? qsTr("You receive") : qsTr("%1 receives").arg(popup.p.name || "")
                color: Theme.surfaceText
                font.pixelSize: 16
                font.bold: true
                elide: Text.ElideRight
            }
            Text {
                text: GameController.formatMoney(popup.gratuity.amount || 0)
                color: Theme.surfaceText
                font.pixelSize: 16
                font.bold: true
            }
        }
    }

    // For a person here: OK, once the dice have stopped.
    FinansButton {
        Layout.alignment: Qt.AlignRight
        Layout.topMargin: 14
        visible: popup.confirm
        enabled: !dice.rolling
        opacity: dice.rolling ? 0 : 1
        text: qsTr("OK")
        onClicked: popup.close()
    }
}
