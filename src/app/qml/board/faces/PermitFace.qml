// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Site permit: a big letter.
Item {
    id: root
    required property Item face // the SquareFace: the square and its helpers

    readonly property bool row: face.width > face.height * 1.2
    BoardPrint {
        face: root.face
        box: parent.row ? Qt.rect(0, 0, face.width * 0.55, face.height * 0.4)
                        : Qt.rect(0, 0, face.width, face.height * 0.2)
        text: qsTr("Site permit").toUpperCase()
        font.weight: Font.Bold
        size: 9
    }
    BoardPrint {
        face: root.face
        box: parent.row ? Qt.rect(face.width * 0.5, 0, face.width * 0.5, face.height)
                        : Qt.rect(0, face.height * 0.2, face.width, face.height * 0.5)
        text: face.sq.permit
        font.weight: Font.Bold
        size: 60
    }
    BoardPrint {
        face: root.face
        box: parent.row ? Qt.rect(0, face.height * 0.4, face.width * 0.55, face.height * 0.6)
                        : Qt.rect(0, face.height * 0.7, face.width, face.height * 0.3)
        text: qsTr("to the first player to get here")
        size: 8
    }
}
