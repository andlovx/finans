// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Square 60: three bands, one for each thing that happens there.
Column {
    id: root
    required property Item face // the SquareFace: the square and its helpers

    readonly property var parts: face.sq.name.split(" · ")
    Repeater {
        model: parent.parts
        Rectangle {
            required property string modelData
            required property int index
            width: face.width
            height: face.height / Math.max(1, face.sq.name.split(" · ").length)
            color: [Theme.bankRed, Theme.cream, Theme.dividendBlue][index % 3]
            border.color: Theme.ink
            border.width: 0.5
            BoardPrint {
                face: root.face
                box: Qt.rect(0, 0, parent.width, parent.height)
                text: face.printText(parent.modelData)
                color: parent.index === 0 ? Theme.textColor("bankDay") : Theme.ink
            }
        }
    }
}
