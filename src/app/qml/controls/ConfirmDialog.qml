// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A yes/no question over a darkened window, in the dialog style (see
// "Dialogs" in docs/DEVELOPMENT.md). The buttons carry our own translations:
// Qt has none in Swedish for its standard buttons.
Dialog {
    id: dialog
    anchors.centerIn: parent
    modal: true
    Overlay.modal: Shade {}
    padding: 0
    background: DialogBackground {}
    header: Label {
        text: dialog.title
        padding: Theme.dialogPadding
        bottomPadding: 6
        font.pixelSize: 19
        font.bold: true
        color: Theme.surfaceText
    }
    footer: DialogButtonBox {
        padding: Theme.dialogPadding
        spacing: 10
        background: null
        FinansButton {
            text: qsTr("Yes")
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        FinansButton {
            text: qsTr("No")
            tint: Theme.buttonNeutral
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
