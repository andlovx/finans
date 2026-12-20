// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The cards of a deck, to browse one at a time: opened by clicking its pile
// on the board, and shown at the bottom left of the board, as the square
// and share details. All the cards there are, in printed order: nothing of
// the game (the pile's order, a card face up or kept).
FinansDialog {
    id: card
    property string deck: "finanstidningen"
    property var cards: []
    property int index: 0
    readonly property var shown: cards[index] || ({})
    readonly property bool tips: deck === "borstips"

    function showDeck(key) {
        if (key !== deck)
            index = 0
        deck = key
        refresh()
        open()
    }
    function refresh() {
        cards = GameController.deckCards(deck)
        index = Math.min(index, Math.max(0, cards.length - 1))
    }
    function step(by) {
        if (cards.length > 0)
            index = (index + by + cards.length) % cards.length
    }

    Connections {
        target: GameController
        enabled: card.visible
        function onLanguageChanged() { card.refresh() }
    }

    centred: false
    modal: false
    focus: true
    x: 16
    y: card.parent ? card.parent.height - (card.parent.bottomInset || 0) - height - 16 : 0
    width: 380
    title: card.tips ? qsTr("Börstips") : qsTr("Finanstidningen")
    subtitle: qsTr("Card %1 of %2").arg(card.index + 1).arg(card.cards.length)
    accent: card.tips ? Theme.tipsPink : Theme.tidningOrange
    accentFrame: false
    closable: true

    // The card: its headline, if it has one, and its text.
    Rectangle {
        Layout.fillWidth: true
        // Room for a long card, the same for most.
        Layout.preferredHeight: Math.max(160, face.implicitHeight + 28)
        radius: 6
        color: Theme.surfaceRaised
        border.color: card.accent
        border.width: 1
        focus: true
        Keys.onLeftPressed: card.step(-1)
        Keys.onRightPressed: card.step(1)
        ColumnLayout {
            id: face
            anchors.fill: parent
            anchors.margins: 14
            spacing: 8
            Text {
                Layout.fillWidth: true
                visible: text.length > 0
                text: card.shown.title || ""
                wrapMode: Text.WordWrap
                font.pixelSize: 15
                font.bold: true
                color: Theme.surfaceText
            }
            Text {
                Layout.fillWidth: true
                Layout.fillHeight: true
                verticalAlignment: Text.AlignTop
                text: card.shown.text || ""
                wrapMode: Text.WordWrap
                font.pixelSize: 13
                color: Theme.surfaceText
            }
        }
    }

    // Browsing: the arrow buttons, or the arrow keys.
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 4
        spacing: 8
        FinansButton {
            Layout.preferredWidth: 52
            text: "‹"
            tint: Theme.buttonNeutral
            enabled: card.cards.length > 1
            focusPolicy: Qt.NoFocus
            onClicked: card.step(-1)
            Accessible.name: qsTr("Previous card")
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("← → to browse")
            font.pixelSize: 12
            color: Theme.surfaceTextDim
        }
        FinansButton {
            Layout.preferredWidth: 52
            text: "›"
            tint: Theme.buttonNeutral
            enabled: card.cards.length > 1
            focusPolicy: Qt.NoFocus
            onClicked: card.step(1)
            Accessible.name: qsTr("Next card")
        }
    }
}
