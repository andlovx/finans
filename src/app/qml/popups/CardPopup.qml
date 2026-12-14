// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// Shows a drawn Finanstidningen / Börstips card: for a few seconds, or,
// with a human at this computer (`confirm`), until Continue is pressed.
Popup {
    id: popup
    property string deck: "finanstidningen"
    property string title
    property string text
    property string playerName
    property bool confirm: false

    function showCard(deckName, cardTitle, cardText, who) {
        deck = deckName
        title = cardTitle
        text = cardText
        playerName = who
        open()
        shownAt = Date.now()
        closeTimer.interval = 5000
        if (!confirm)
            closeTimer.restart()
    }
    // Something else waits to be shown: close soon, once read for a moment.
    property double shownAt: 0
    function hurry() {
        if (!visible || confirm)
            return
        closeTimer.interval = Math.max(1, 2000 - (Date.now() - shownAt))
        closeTimer.restart()
    }

    readonly property bool tips: deck === "borstips"
    // The printed colours of the two decks (see "Dialogs" in docs/DEVELOPMENT.md).
    readonly property color paper: tips ? Theme.tipsPink : "#f0d9b0"
    readonly property color edge: tips ? "#a5574a" : Theme.tidningOrange

    anchors.centerIn: Overlay.overlay
    // Every card the same size, as printed cards are, lying in the golden
    // ratio; the longest text (Fastighetsskatt) still fits.
    width: 440
    height: Math.round(width / 1.618) + (confirm ? continueButton.height + 12 : 0)
    modal: false
    padding: 22
    topPadding: 18
    closePolicy: Popup.CloseOnPressOutside | Popup.CloseOnEscape
    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "scale"; from: 0.6; to: 1; duration: 220; easing.type: Easing.OutBack }
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 180 }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 200 } }

    Timer { id: closeTimer; interval: 5000; onTriggered: popup.close() }

    // A printed card: the paper, its coloured edge and a thin frame inside.
    background: Rectangle {
        radius: 8
        color: popup.paper
        border.color: popup.edge
        border.width: 3
        Rectangle {
            anchors.fill: parent
            anchors.margins: 8
            radius: 4
            color: "transparent"
            border.color: Qt.rgba(popup.edge.r, popup.edge.g, popup.edge.b, 0.55)
            border.width: 1
        }
    }

    contentItem: Item {
        // Masthead between two rules, as on the printed cards, and who drew it.
        Column {
            id: masthead
            width: parent.width
            spacing: 5
            Rectangle { width: parent.width; height: 1; color: popup.edge }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: popup.tips ? qsTr("BÖRSTIPS") : qsTr("FINANSTIDNINGEN")
                font.family: "serif"
                font.pixelSize: 15
                font.bold: true
                font.letterSpacing: 3
                color: Theme.navy
            }
            Rectangle { width: parent.width; height: 1; color: popup.edge }
            Text {
                width: parent.width
                topPadding: 3
                visible: text.length > 0
                horizontalAlignment: Text.AlignHCenter
                text: popup.playerName
                font.pixelSize: 11
                font.italic: true
                color: "#6b5b47"
            }
        }

        // The card's title and text, centred in the space below.
        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: (masthead.height - (popup.confirm ? continueButton.height + 12 : 0)) / 2
            spacing: 8
            Text {
                visible: popup.title.length > 0
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: popup.title
                font.family: "serif"
                font.pixelSize: 17
                font.bold: true
                color: Theme.ink
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                lineHeight: 1.15
                // Keep "20 %" and "4.000 kr" on one line.
                text: popup.text.replace(/(\d) (%|kr)/g, "$1\u00a0$2")
                font.pixelSize: 13
                color: Theme.ink
            }
        }

        // With a human here the card waits to be read.
        FinansButton {
            id: continueButton
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            visible: popup.confirm
            text: qsTr("Continue")
            tint: popup.edge
            onClicked: popup.close()
        }
    }
}
