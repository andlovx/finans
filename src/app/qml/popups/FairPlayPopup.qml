// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Why the fair play check failed (core/fairplay.h), from the game-over box:
// the first event that differs, or the end state, field by field, as this
// computer saw it and as the game played through again gives it. The whole
// report is in a file, to be sent to whoever looks into it.
FinansDialog {
    id: popup
    readonly property var details: GameController.fairPlayDetails
    readonly property var fields: details.fields || []

    closable: true
    width: Math.min(640, (parent ? parent.width : 640) - 40)
    title: qsTr("Fair play check")
    subtitle: popup.details.event || ""
    accent: Theme.surfaceNegative

    Text {
        Layout.fillWidth: true
        text: GameController.fairPlay
        wrapMode: Text.WordWrap
        color: Theme.surfaceNegative
        font.pixelSize: 14
        font.bold: true
    }

    // What differs: one row a field.
    GridLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        visible: popup.fields.length > 0
        columns: 3
        columnSpacing: 14
        rowSpacing: 6
        Text {
            text: qsTr("Field")
            color: Theme.surfaceTextDim
            font.pixelSize: 13
        }
        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: qsTr("Seen in the game")
            color: Theme.surfaceTextDim
            font.pixelSize: 13
        }
        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: qsTr("Played through again")
            color: Theme.surfaceTextDim
            font.pixelSize: 13
        }
        Repeater {
            model: popup.fields
            delegate: Text {
                required property var modelData
                required property int index
                // A row a field: its name here, its values in the next two.
                Layout.row: index + 1
                Layout.column: 0
                Layout.alignment: Qt.AlignTop
                text: modelData.name
                color: Theme.surfaceText
                font.pixelSize: 13
                font.family: "monospace"
            }
        }
        Repeater {
            model: popup.fields
            delegate: Text {
                required property var modelData
                required property int index
                Layout.row: index + 1
                Layout.column: 1
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: modelData.seen
                wrapMode: Text.WrapAnywhere
                color: Theme.surfaceText
                font.pixelSize: 13
                font.family: "monospace"
            }
        }
        Repeater {
            model: popup.fields
            delegate: Text {
                required property var modelData
                required property int index
                Layout.row: index + 1
                Layout.column: 2
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: modelData.replayed
                wrapMode: Text.WrapAnywhere
                color: Theme.surfaceNegative
                font.pixelSize: 13
                font.family: "monospace"
            }
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 6
        text: popup.details.file ? qsTr("The whole report is saved in %1.").arg(popup.details.file)
                                 : qsTr("The report could not be saved.")
        wrapMode: Text.WrapAnywhere
        color: Theme.surfaceTextDim
        font.pixelSize: 13
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 14
        spacing: 10
        FinansButton {
            text: qsTr("Copy")
            onClicked: GameController.copyFairPlayDetails()
        }
        FinansButton {
            visible: !!popup.details.file
            text: qsTr("Show file")
            onClicked: GameController.showFairPlayFile()
        }
        Item { Layout.fillWidth: true }
        FinansButton {
            text: qsTr("Close")
            tint: Theme.buttonNeutral
            onClicked: popup.close()
        }
    }
}
