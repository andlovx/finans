// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Go to prison: what to do, the pointing hand, and the comfort after it.
Item {
    id: root
    required property Item face // the SquareFace: the square and its helpers

    readonly property var parts: face.sq.name.split(/,\s*/)
    BoardPrint {
        face: root.face
        box: face.part(0, 0.32)
        text: face.printText(parent.parts[0].toUpperCase())
        font.weight: Font.Bold
    }
    FacePicture { face: root.face; box: face.part(0.32, 0.58) }
    BoardPrint {
        face: root.face
        box: face.part(0.58, 1)
        text: face.printText(parent.parts.slice(1).join(", "))
    }
}
