// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The middle of the board, in board units (1000 x 1000), as on the original:
// the inner track's black panel framed in blue, the evening sky with the
// city's skyline, FINANS round the bank, the card piles and the banking hall.
Item {
    id: centre
    width: 1000
    height: 1000
    // A card pile clicked: "finanstidningen" or "borstips".
    signal deckActivated(string key)

    // Where the inner track ends; it follows the shape of the board.
    readonly property real innerRight: GameController.boardExtras.innerRight

    Rectangle {
        x: 0; y: 145; width: centre.innerRight + 34; height: 710
        color: "#5d80ae"
    }
    // The panel's edge is as close to 14–17 and 18–26 as to 27–30.
    Rectangle {
        x: 0; y: 159; width: centre.innerRight + 4; height: 682
        radius: 12
        color: Theme.boardBase
        // Square on the left, where the panel meets the board's edge.
        Rectangle { width: 20; height: parent.height; color: parent.color }
    }
    Skyline {
        // Upright it is 710 long and reaches from beside the panel to the
        // fan; turned, the ground faces the bank.
        readonly property real from: centre.innerRight + 16
        width: 710
        height: 523 - from
        blueEnd: 0.12
        x: (from + 523) / 2 - width / 2
        y: GameController.boardExtras.bank.cy - height / 2
        rotation: -90
    }

    // FINANS, twice, round the outside of the fan
    Repeater {
        model: {
            const bank = GameController.boardExtras.bank
            const out = []
            for (const from of [206, 124]) {
                for (let i = 0; i < 6; ++i) {
                    const a = from + i * 5.9
                    const r = bank.r + 176 // just outside the fan
                    out.push({ letter: "FINANS"[i], angle: a,
                               x: bank.cx + r * Math.cos(a * Math.PI / 180), y: bank.cy + r * Math.sin(a * Math.PI / 180) })
                }
            }
            return out
        }
        Text {
            required property var modelData
            x: modelData.x - width / 2
            y: modelData.y - height / 2
            rotation: modelData.angle + 90 // the top of the letters away from the bank
            text: modelData.letter
            font.family: Theme.printFont
            font.pixelSize: 54
            font.bold: true
            color: "#5e9a7d"
        }
    }

    // Card piles, with their names on a label strip, and the rule
    // for taking cards in a framed box.
    Repeater {
        model: [
            { key: "finanstidningen", color: Theme.tidningOrange, text: qsTr("FINANSTIDNINGEN") },
            { key: "borstips", color: Theme.tipsPink, text: qsTr("BÖRSTIPS") }
        ]
        Rectangle {
            id: pile
            required property var modelData
            // Click to browse the deck's cards (DeckInfoPopup).
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: centre.deckActivated(pile.modelData.key)
            }
            readonly property var r: GameController.boardExtras.decks[modelData.key]
            x: r[0]; y: r[1]; width: r[2]; height: r[3]
            color: modelData.color
            border.color: Theme.ink
            border.width: 1
            Rectangle {
                width: parent.width * 0.14
                height: parent.height
                color: Theme.cream
                border.color: Theme.ink
                border.width: 1
                Text {
                    anchors.centerIn: parent
                    rotation: -90
                    text: pile.modelData.text
                    font.family: Theme.printFont
                    font.pixelSize: Math.min(parent.width * 0.6, pile.height * 0.9 / Math.max(1, text.length) * 1.7)
                    font.bold: true
                    color: Theme.ink
                }
            }
        }
    }
    Rectangle {
        readonly property var r: GameController.boardExtras.note
        x: r[0]; y: r[1]; width: r[2]; height: r[3]
        color: "transparent"
        border.color: Theme.stripYellow
        border.width: 2
        Text {
            anchors.centerIn: parent
            width: parent.height - 16
            height: parent.width - 8
            rotation: -90
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            fontSizeMode: Text.Fit
            text: qsTr("A player must complete one lap before taking a card for the first time")
            font.family: Theme.printFont
            font.weight: Font.DemiBold
            font.pixelSize: 15
            color: Theme.cream
        }
    }

    // The banking hall inside the horseshoe: upright it is 392 wide
    // and 334 high, and it faces a player at the right edge.
    BankHall {
        readonly property var bank: GameController.boardExtras.bank
        width: 2 * bank.r
        height: 1000 - (bank.cx - bank.r)
        x: (bank.cx - bank.r + 1000) / 2 - width / 2
        y: bank.cy - height / 2
        rotation: -90
    }
}
