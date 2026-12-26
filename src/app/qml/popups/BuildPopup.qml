// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// What can be built this turn (rule a), opened from the narrow side panel
// (CompactPanel), which has no room for the list. Not modal, and can be
// dragged by its header, like the bank; the board is not dimmed, so the
// plot pointed at in the list shows on it. It closes once nothing more can
// be built.
FinansDialog {
    id: popup

    signal buildRequested(var offer)
    signal squarePointed(int square)
    signal detailsRequested(int square)

    function show() {
        x = (parent.width - width) / 2
        y = (parent.height - height) / 2
        open()
    }
    function keepInside() {
        x = Math.max(0, Math.min(x, parent.width - width))
        y = Math.max(0, Math.min(y, parent.height - height))
    }
    Connections {
        target: popup.parent
        enabled: popup.visible
        function onWidthChanged() { popup.keepInside() }
        function onHeightChanged() { popup.keepInside() }
    }
    readonly property bool canBuild: GameController.localTurn && GameController.builds.length > 0
    onCanBuildChanged: if (!canBuild) close()

    width: Math.min(440, parent ? parent.width - 40 : 440)
    centred: false
    modal: false
    draggable: true
    onDragged: keepInside()
    closable: true
    closePolicy: Popup.CloseOnEscape
    title: qsTr("Build")

    BuildList {
        Layout.fillWidth: true
        onBuildRequested: (o) => popup.buildRequested(o)
        onSquarePointed: (square) => popup.squarePointed(square)
        onDetailsRequested: (square) => popup.detailsRequested(square)
    }
}
