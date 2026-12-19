// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Saves the game hosted here under a name, to be played on another day
// from "Saved games" on the start window.
FinansDialog {
    id: dialog
    property string error

    function ask() {
        nameField.text = GameController.defaultSaveName()
        error = ""
        open()
        nameField.selectAll()
        nameField.forceActiveFocus()
    }

    width: Math.min(440, parent ? parent.width - 40 : 440)
    focus: true
    closable: true
    closePolicy: Popup.CloseOnEscape
    title: qsTr("Save game")
    subtitle: qsTr("Continue it another day from Saved games.")

    FinansTextField {
        id: nameField
        Layout.fillWidth: true
        placeholderText: qsTr("Name")
        onAccepted: saveButton.clicked()
    }
    Text {
        Layout.fillWidth: true
        visible: dialog.error !== ""
        text: dialog.error
        wrapMode: Text.WordWrap
        color: Theme.surfaceNegative
        font.pixelSize: 14
    }
    RowLayout {
        Layout.topMargin: 6
        spacing: 10
        Item { Layout.fillWidth: true }
        FinansButton {
            text: qsTr("Cancel")
            tint: Theme.buttonNeutral
            onClicked: dialog.close()
        }
        FinansButton {
            id: saveButton
            text: qsTr("Save")
            enabled: GameController.canSave
            onClicked: {
                dialog.error = GameController.saveGame(nameField.text)
                if (dialog.error === "") {
                    dialog.close()
                    GameController.notify(qsTr("The game is saved."))
                }
            }
        }
    }
}
