// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// A traffic or amusement place: the name, its picture, the price. On a
// squat square (the amusement places) the picture comes first and the
// name and price sit together by the strip, as on the original.
Item {
    id: root
    required property Item face // the SquareFace: the square and its helpers

    readonly property bool squat: !face.sideways && face.height < face.width * 1.4
    readonly property bool drawn: !!face.sq.picture && !face.sideways
    BoardPrint {
        face: root.face
        box: face.sideways ? face.part(0, 0.5)
                           : !parent.drawn ? face.part(0, 0.26)
                           : parent.squat ? face.part(0.56, 0.8) : face.part(0, 0.22)
        text: face.printText(face.sq.name.toUpperCase())
        font.weight: Font.Bold
    }
    FacePicture {
        face: root.face
        visible: parent.drawn
        box: parent.squat ? face.part(0.02, 0.58)
                          : face.sq.price > 0 ? face.part(0.21, 0.8) : face.part(0.21, 0.97)
    }
    FacePriceTag { face: root.face; box: face.sideways ? face.part(0.5, 1) : face.part(0.8, 1) }
}
