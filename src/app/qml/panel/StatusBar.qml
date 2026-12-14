// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A thin, see-through bar over the board's bottom edge that tells what
// just happened, one line at a time: purchases, rent, the gratuity, prison.
// Nothing in it needs an answer; the same lines stay on the side panel's
// Events tab. Lines that come together are shown one after the other,
// faster when many wait. While `hold` is set (the board still shows dice,
// a walk or a card) they wait, so that what a move caused is told after it.
Rectangle {
    id: bar
    signal hide()

    implicitHeight: 30
    color: Qt.rgba(0.075, 0.09, 0.125, 0.75)

    property bool hold: false
    property var waiting: []
    property string shown: ""
    onHoldChanged: if (!hold && !pace.running) next()

    function next() {
        if (hold || waiting.length === 0)
            return
        shown = waiting[0]
        waiting = waiting.slice(1)
        fadeIn.restart()
        pace.interval = waiting.length > 4 ? 250 : waiting.length > 1 ? 700 : 1400
        pace.restart()
    }

    Connections {
        target: GameController
        function onLogAppended(line) {
            bar.waiting = bar.waiting.concat([line])
            if (!pace.running)
                bar.next()
        }
        function onLogChanged() {
            // A new game.
            if (GameController.log.length === 0) {
                bar.waiting = []
                bar.shown = ""
            }
        }
    }
    Timer {
        id: pace
        onTriggered: bar.next()
    }

    Rectangle {
        anchors.top: parent.top
        width: parent.width
        height: 1
        color: Theme.surfaceBorder
    }

    Label {
        id: line
        anchors.left: parent.left
        anchors.right: hideButton.left
        anchors.leftMargin: 12
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: bar.shown
        elide: Text.ElideRight
        color: Theme.surfaceText
        font.pixelSize: 13
        NumberAnimation on opacity { id: fadeIn; from: 0.2; to: 1; duration: 200 }
    }

    ToolButton {
        id: hideButton
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 30
        height: 30
        text: "×"
        font.pixelSize: 16
        palette.buttonText: Theme.surfaceTextDim
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Hide the status bar (S)")
        Accessible.name: qsTr("Hide the status bar")
        onClicked: bar.hide()
    }
}
