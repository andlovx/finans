// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The bank's blue and red squares: zigzag edging along the two sides
// that face the neighbouring squares.
Item {
    id: root
    required property Item face // the SquareFace: the square and its helpers

    readonly property bool wide: face.sq.forwardSide === "left" || face.sq.forwardSide === "right"
    readonly property real edge: Math.min(face.width, face.height) * 0.07
    readonly property real inset: Math.min(face.width, face.height) * 0.025
    Zigzag {
        x: parent.wide ? parent.inset : face.pad
        y: parent.wide ? face.pad : parent.inset
        width: parent.wide ? parent.edge : face.width - 2 * face.pad
        height: parent.wide ? face.height - 2 * face.pad : parent.edge
    }
    Zigzag {
        x: parent.wide ? face.width - parent.inset - parent.edge : face.pad
        y: parent.wide ? face.pad : face.height - parent.inset - parent.edge
        width: parent.wide ? parent.edge : face.width - 2 * face.pad
        height: parent.wide ? face.height - 2 * face.pad : parent.edge
    }
    BoardPrint {
        face: root.face
        readonly property real m: parent.inset + parent.edge
        box: parent.wide ? Qt.rect(m, 0, face.width - 2 * m, face.height)
                         : Qt.rect(0, m, face.width, face.height - 2 * m)
        text: face.printText(face.sq.name)
    }
}
