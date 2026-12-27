// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// A bond draw (rule t), in its turn on the board like a drawn card: the
// bank's two dice roll, then the three winning numbers, their prizes and
// who holds each; a holder in prison gets no prize (rule i), which the row
// says. Closes by itself after a while, or, when it concerns a
// person at this computer (`confirm`), when OK is pressed; or when clicked away.
FinansDialog {
    id: popup
    property var draw: ({})
    property bool confirm: false
    readonly property var rows: {
        const r = []
        const n = draw.numbers || []
        for (let i = 0; i < n.length; ++i)
            r.push({ number: n[i], prize: (draw.prizes || [])[i] || 0, winner: (draw.winners || [])[i],
                     inPrison: (draw.inPrison || [])[i] === true })
        return r
    }

    function showDraw(d) {
        draw = d
        open()
        dice.roll(d.dice || [1, 1])
        shownAt = Date.now()
        closeTimer.interval = 7000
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
    Timer { id: closeTimer; interval: 7000; onTriggered: popup.close() }

    modal: false
    closable: true
    closePolicy: Popup.CloseOnPressOutside | Popup.CloseOnEscape
    width: 380
    title: draw.kind === "great" ? qsTr("The great bond draw") : qsTr("The small bond draw")
    subtitle: qsTr("The bank throws the dice")

    DiceView {
        id: dice
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 4
        Layout.bottomMargin: 10
        dieSize: 44
    }

    // The winners, once the dice have stopped.
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 6
        opacity: dice.rolling ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: 250 } }
        Repeater {
            model: popup.rows
            RowLayout {
                id: row
                required property var modelData
                readonly property var holder: modelData.winner !== undefined && modelData.winner >= 0
                                              ? GameController.players[modelData.winner] : undefined
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.preferredWidth: 90
                    text: GameController.formatMoney(row.modelData.prize)
                    color: row.modelData.inPrison ? Theme.surfaceTextDim : Theme.surfaceText
                    font.pixelSize: 15
                    font.bold: true
                    font.strikeout: row.modelData.inPrison
                }
                Text {
                    Layout.preferredWidth: 60
                    text: qsTr("No. %1").arg(row.modelData.number)
                    color: Theme.surfaceText
                    font.pixelSize: 15
                }
                Rectangle {
                    visible: row.holder !== undefined
                    implicitWidth: 10
                    implicitHeight: 10
                    radius: 5
                    color: row.holder && row.holder.color ? row.holder.color : Theme.surfaceBorder
                }
                Text {
                    Layout.fillWidth: true
                    // A person here: "you".
                    readonly property string name: !row.holder ? qsTr("No one holds it")
                          : row.holder.local === true && !row.holder.ai ? qsTr("You") : row.holder.name
                    text: row.modelData.inPrison ? qsTr("%1, in prison: no prize").arg(name) : name
                    color: row.holder && !row.modelData.inPrison ? Theme.surfaceText : Theme.surfaceTextDim
                    font.pixelSize: 15
                    // "in prison: no prize" may need a second line.
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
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
