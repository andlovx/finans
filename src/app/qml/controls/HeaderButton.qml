// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A button with a drawn icon in a dialog's header: the base of SearchButton
// and CloseButton, which are the same size and so stand in line. The icon is
// drawn in a box of 18 by 18. On a phone as large as a finger needs.
ToolButton {
    id: control
    property bool active: false
    default property alias icon18: box.data
    readonly property color iconColor: active ? Theme.accent : Theme.surfaceText
    implicitWidth: Theme.phone ? 48 : 36
    implicitHeight: Theme.phone ? 48 : 36
    focusPolicy: Qt.NoFocus

    contentItem: Item {
        Item {
            id: box
            anchors.centerIn: parent
            width: 18
            height: 18
            scale: Theme.phone ? 1.3 : 1
        }
    }
    background: Rectangle {
        radius: 6
        color: control.down ? Theme.surfaceSelected : control.hovered || control.active ? Theme.surfaceHover : "transparent"
    }
}
