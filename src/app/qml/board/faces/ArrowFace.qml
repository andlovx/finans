// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Move on: the big yellow arrow along the track, pointing the way the
// player goes: forward, or back on the "go back" squares.
Item {
    id: root
    required property Item face // the SquareFace: the square and its helpers

    BlockArrow {
        id: arrowShape
        x: face.pad * 0.6
        y: face.pad * 0.6
        width: face.width - face.pad * 1.2
        height: face.height - face.pad * 1.2
        direction: face.sq.movesBack ? ({ bottom: "up", top: "down", right: "left", left: "right" })[face.sq.forwardSide]
                                     : ({ bottom: "down", top: "up", right: "right", left: "left" })[face.sq.forwardSide]
    }
    BoardPrint {
        face: root.face
        box: Qt.rect(arrowShape.x + arrowShape.shaftRect.x, arrowShape.y + arrowShape.shaftRect.y,
                     arrowShape.shaftRect.width, arrowShape.shaftRect.height)
        text: face.printText(face.sq.name)
        color: Theme.ink
    }
}
