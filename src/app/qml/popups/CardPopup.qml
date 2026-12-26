// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Shows a drawn Finanstidningen / Börstips card, in the look of the other
// dialogs (see "Dialogs" in docs/DEVELOPMENT.md) with the deck's colour as
// the accent, as in the deck browser: for a few seconds, or, for a person
// at this computer (`confirm`), until Continue is pressed. Also shows the
// Finanstidningen headline lying face up (showHeadline), until closed.
FinansDialog {
    id: popup
    property string deck: "finanstidningen"
    property string cardTitle
    property string cardText
    property int playerId: -1
    property bool confirm: false
    // A card being drawn, not the headline lying face up.
    property bool drawn: true
    readonly property var p: GameController.players[playerId] || ({})

    function showCard(deckName, title, text, who) {
        deck = deckName
        cardTitle = title
        cardText = text
        playerId = who
        drawn = true
        open()
        shownAt = Date.now()
        closeTimer.interval = 5000
        if (!confirm)
            closeTimer.restart()
    }
    function showHeadline(title, text) {
        deck = "finanstidningen"
        cardTitle = title
        cardText = text
        playerId = -1
        drawn = false
        closeTimer.stop()
        open()
    }
    // Something else waits to be shown: close soon, once read for a moment.
    property double shownAt: 0
    function hurry() {
        if (!visible || confirm || !drawn)
            return
        closeTimer.interval = Math.max(1, 2000 - (Date.now() - shownAt))
        closeTimer.restart()
    }
    Timer { id: closeTimer; interval: 5000; onTriggered: popup.close() }

    readonly property bool tips: deck === "borstips"

    modal: false
    closable: true
    closePolicy: Popup.CloseOnPressOutside | Popup.CloseOnEscape
    width: 420
    title: tips ? qsTr("Börstips") : qsTr("Finanstidningen")
    // To a person here (`confirm`): "you".
    subtitle: !drawn ? "" : popup.confirm ? qsTr("You draw a card") : qsTr("%1 draws a card").arg(popup.p.name || "")
    icon: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
    accent: tips ? Theme.tipsPink : Theme.tidningOrange
    accentFrame: false
    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "scale"; from: 0.8; to: 1; duration: 200; easing.type: Easing.OutBack }
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 180 }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 200 } }

    // The card: its headline, if it has one, and its text. Every card the
    // same size, as printed cards are; the longest text still fits.
    Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 4
        Layout.preferredHeight: Math.max(150, face.implicitHeight + 28)
        radius: 6
        color: Theme.surfaceRaised
        border.color: popup.accent
        border.width: 1
        ColumnLayout {
            id: face
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: 14
            spacing: 8
            Text {
                Layout.fillWidth: true
                visible: text.length > 0
                text: popup.cardTitle
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 16
                font.bold: true
                color: Theme.surfaceText
            }
            Text {
                Layout.fillWidth: true
                // Keep "20 %" and "4.000 kr" on one line.
                text: popup.cardText.replace(/(\d) (%|kr)/g, "$1 $2")
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                lineHeight: 1.15
                font.pixelSize: 14
                color: Theme.surfaceText
            }
        }
    }

    // For a person here the card waits to be read.
    FinansButton {
        Layout.alignment: Qt.AlignRight
        Layout.topMargin: 14
        visible: popup.confirm
        text: qsTr("Continue")
        onClicked: popup.close()
    }
}
