// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The printed board, 1000 units square: the blue rim (reaching 14 units
// outside), the middle and the squares, with their owners' frames. Drawn on
// the flat board (BoardView) and as the surface of the 3D board (Board3D).
Item {
    id: surface
    width: 1000
    height: 1000

    // A square the pointer is over, shown lighter like a hovered one: on the
    // 3D board, where the squares cannot see the pointer themselves.
    property int hoveredSquare: 0

    signal squareActivated(int number)
    signal squareFocusRequested(int number)

    // Board base with the blue rim of the original
    Rectangle {
        anchors.fill: parent
        anchors.margins: -14
        color: Theme.boardEdge
        radius: 6
        Rectangle { anchors.fill: parent; anchors.margins: 6; color: Theme.boardBase; radius: 3 }
    }

    // The middle of the board: the inner track's panel, the skyline,
    // FINANS round the bank, the card piles and the banking hall.
    BoardCentre { anchors.fill: parent }

    Repeater {
        model: GameController.squares
        BoardSquare {
            required property var modelData
            sq: modelData
            owner: GameController.owners[modelData.number] !== undefined ? GameController.owners[modelData.number] : -1
            ownerColor: owner >= 0 && GameController.players[owner] ? GameController.players[owner].color : "transparent"
            mortgaged: GameController.mortgages[modelData.number] !== undefined
            pool: GameController.pools[modelData.number] || 0
            highlighted: hovered || surface.hoveredSquare === modelData.number
                         || GameController.pendingSquare === modelData.number
            onActivated: (n) => surface.squareActivated(n)
            onFocusRequested: (n) => surface.squareFocusRequested(n)
        }
    }
}
