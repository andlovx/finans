// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Saves the game under a name, to be played on another day from "Saved
// games" on the start window. A game on another server is saved by its
// host: the save file comes back from the server.
FinansDialog {
    id: dialog
    property string error
    property bool saving: false

    function ask() {
        nameField.text = GameController.defaultSaveName()
        error = ""
        saving = false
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

    Connections {
        target: GameController
        function onSaveFinished(error) {
            if (!dialog.saving)
                return
            dialog.saving = false
            dialog.error = error
            if (error === "") {
                dialog.close()
                GameController.notify(qsTr("The game is saved."))
            }
        }
    }

    FinansTextField {
        id: nameField
        Layout.fillWidth: true
        placeholderText: qsTr("Name")
        onAccepted: if (saveButton.enabled) saveButton.clicked()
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
            enabled: GameController.canSave && !dialog.saving
            onClicked: {
                dialog.error = ""
                dialog.saving = true
                const error = GameController.saveGame(nameField.text)
                if (error !== "") {
                    dialog.saving = false
                    dialog.error = error
                }
            }
        }
    }
}
