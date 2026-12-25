// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// A decision the game waits for: buying or selling a ticket, which way to
// move, bail, a bond on square 60 in good times, ... The engine describes the
// choice; this popup only shows it to the player at this computer it belongs to.
// An option that costs more cash than the player has (rule b) says what the
// bank would lend or buy to cover it:
// choosing it takes those first. Or the player goes to the bank and
// chooses; the question shows again when the bank closes. Pointing at an
// option that leads to a square shows that square (squarePointed).
FinansDialog {
    id: popup
    readonly property var c: GameController.choice
    readonly property var p: c.player !== undefined ? (GameController.players[c.player] || ({})) : ({})
    readonly property var options: c.options || []
    // In a grid (many options, or bond numbers however few), declining
    // ("skip") gets a button of its own below it.
    readonly property bool grid: c.grid === true || options.length > 4
    readonly property var gridOptions: grid ? options.filter(o => o.id !== "skip") : options
    readonly property var skipOption: grid ? options.find(o => o.id === "skip") : undefined

    // Shown once the board has shown what led to it, and not over the bank.
    property bool ready: true
    property bool bankOpen: false
    signal bankRequested()
    // The pointer is on an option leading to this square, or left it (0).
    signal squarePointed(int square)
    onVisibleChanged: if (!visible) squarePointed(0)
    visible: c.kind !== undefined && ready && !bankOpen
    // Too little cash for an option, and loans and sales that would cover it.
    readonly property bool lacksCash: (c.shortText || "").length > 0
    readonly property bool covered: c.covered === true

    width: Math.min(460, parent ? parent.width - 40 : 460)
    closePolicy: Popup.NoAutoClose
    // Not modal: the board, the side panel and a player's assets help decide.
    modal: false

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
    // Too little cash: what the bank would do about it.
    Text {
        Layout.fillWidth: true
        visible: popup.lacksCash
        wrapMode: Text.WordWrap
        text: (popup.c.shortText || "") + " "
              + (popup.covered ? qsTr("Choosing it first takes these loans and sales:")
                               : qsTr("Loans and sales to the bank cannot cover it."))
        font.pixelSize: 14
        font.bold: true
        color: Theme.surfaceText
    }
    Repeater {
        model: popup.lacksCash && popup.covered ? popup.c.plan : []
        RowLayout {
            required property var modelData
            Layout.fillWidth: true
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: "• " + modelData.text
                elide: Text.ElideRight
                font.pixelSize: 14
                color: Theme.surfaceText
            }
            Text {
                text: "+" + GameController.formatMoney(modelData.price)
                font.pixelSize: 14
                font.bold: true
                color: "#8fd6a8"
            }
        }
    }
    // Short options (1–10 steps, bond numbers) in a grid, few long ones in a column.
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
                // Too little cash: only with the loans and sales above.
                enabled: !modelData.short || popup.covered
                onClicked: GameController.choose(modelData.id, modelData.short === true)
                onHoveredChanged: if (modelData.square > 0) popup.squarePointed(hovered ? modelData.square : 0)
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
    FinansButton {
        Layout.fillWidth: true
        Layout.topMargin: 6
        visible: popup.lacksCash
        text: qsTr("Choose myself…")
        tint: Theme.buttonNeutral
        onClicked: popup.bankRequested()
    }
}
