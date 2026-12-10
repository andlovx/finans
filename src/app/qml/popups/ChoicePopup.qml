// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// A decision the game waits for: buying or selling a ticket, which way to
// move, bail, a bond on square 60 in good times, ... The engine describes the
// choice; this popup only shows it to the player at this computer it belongs to.
FinansDialog {
    id: popup
    readonly property var c: GameController.choice
    readonly property var p: c.player !== undefined ? (GameController.players[c.player] || ({})) : ({})
    readonly property var options: c.options || []

    // Shown once the board has shown what led to it.
    property bool ready: true
    visible: c.kind !== undefined && ready

    width: Math.min(460, parent ? parent.width - 40 : 460)
    closePolicy: Popup.NoAutoClose

    title: popup.c.title || ""
    subtitle: popup.p.name || ""
    icon: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
    accent: popup.p.color || Theme.surfaceBorder
    accentFrame: false

    Text {
        Layout.fillWidth: true
        visible: text.length > 0
        wrapMode: Text.WordWrap
        text: popup.c.text || ""
        font.pixelSize: 14
        color: Theme.surfaceText
    }
    // Many short options (1–10 steps) in a grid, few long ones in a column.
    GridLayout {
        Layout.fillWidth: true
        columns: popup.options.length > 4 ? 5 : 1
        rowSpacing: 6
        columnSpacing: 6
        Repeater {
            model: popup.options
            FinansButton {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                text: modelData.label
                // The first option is the one that does something.
                tint: index === 0 || popup.options.length > 4 ? Theme.arrowGreen : "#56606f"
                onClicked: GameController.choose(modelData.id)
            }
        }
    }
}
