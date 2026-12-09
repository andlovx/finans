// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

Row {
    id: dice
    property var values: [1, 1]
    property bool rolling: rollTimer.running
    // Rolling, or just stopped: the dice turn upright and the result shows
    // for a moment before a marker starts to walk.
    readonly property bool busy: rolling || settleTimer.running
    property real dieSize: 46
    spacing: 12

    function roll(finalValues) {
        target = finalValues
        ticks = 0
        rollTimer.start()
    }

    property var target: []
    property int ticks: 0

    Timer {
        id: rollTimer
        interval: 60
        repeat: true
        onTriggered: {
            dice.ticks++
            if (dice.ticks > 9) {
                stop()
                settleTimer.start()
                dice.values = dice.target
                return
            }
            const v = []
            for (let i = 0; i < dice.target.length; ++i)
                v.push(1 + Math.floor(Math.random() * 6))
            dice.values = v
        }
    }

    Timer { id: settleTimer; interval: 300 }

    Repeater {
        model: dice.values.length
        Rectangle {
            id: die
            required property int index
            readonly property int value: dice.values[index] || 0
            width: dice.dieSize
            height: dice.dieSize
            radius: dice.dieSize * 0.18
            color: "#fbf7ef"
            border.color: "#8a7a62"
            border.width: 1
            rotation: dice.rolling ? (dice.ticks * 37 + index * 50) % 360 : 0
            Behavior on rotation { enabled: !dice.rolling; NumberAnimation { duration: 150 } }

            readonly property var pips: ({
                0: [], 1: [4], 2: [0, 8], 3: [0, 4, 8], 4: [0, 2, 6, 8],
                5: [0, 2, 4, 6, 8], 6: [0, 2, 3, 5, 6, 8]
            })

            Grid {
                anchors.fill: parent
                anchors.margins: dice.dieSize * 0.14
                columns: 3
                Repeater {
                    model: 9
                    Item {
                        required property int index
                        width: (dice.dieSize * 0.72) / 3
                        height: width
                        Rectangle {
                            anchors.centerIn: parent
                            width: parent.width * 0.62
                            height: width
                            radius: width / 2
                            color: "#1b1b1b"
                            visible: (die.pips[die.value] || []).indexOf(parent.index) >= 0
                        }
                    }
                }
            }
        }
    }
}
