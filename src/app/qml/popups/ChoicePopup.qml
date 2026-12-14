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
    // In a grid, declining ("skip") gets a button of its own below it.
    readonly property bool grid: options.length > 4
    readonly property var gridOptions: grid ? options.filter(o => o.id !== "skip") : options
    readonly property var skipOption: grid ? options.find(o => o.id === "skip") : undefined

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
        columns: popup.grid ? 5 : 1
        rowSpacing: 6
        columnSpacing: 6
        Repeater {
            model: popup.gridOptions
            FinansButton {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1 // equal columns
                text: modelData.label
                // The first option is the one that does something.
                tint: index === 0 || popup.grid ? Theme.arrowGreen : "#56606f"
                onClicked: GameController.choose(modelData.id)
            }
        }
    }
    FinansButton {
        Layout.fillWidth: true
        Layout.topMargin: 6
        visible: popup.skipOption !== undefined
        text: popup.skipOption ? popup.skipOption.label : ""
        tint: "#56606f"
        onClicked: GameController.choose("skip")
    }
}
