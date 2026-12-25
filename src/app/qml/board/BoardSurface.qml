// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The printed board, 1000 units square: the blue rim (reaching 14 units
// outside), the middle and the squares, with their owners' frames and discs. Drawn on
// the flat board (BoardView) and as the surface of the 3D board (Board3D).
Item {
    id: surface
    width: 1000
    height: 1000

    // A square the pointer is over, shown lighter like a hovered one: on the
    // 3D board, where the squares cannot see the pointer themselves.
    property int hoveredSquare: 0
    // The owners' discs; off from the driver's seat, where bulbs stand up.
    property bool ownerDiscs: true
    // A square pointed at elsewhere (BoardView.pointedSquare), likewise.
    property int pointedSquare: 0
    // The squares a piece is still to walk over, the last where it stops
    // (BoardView.shownRoute), marked on the board.
    property var route: []

    signal squareActivated(int number)
    signal squareFocusRequested(int number)
    signal deckActivated(string key)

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
    BoardCentre { anchors.fill: parent; onDeckActivated: (key) => surface.deckActivated(key) }

    // The black leads that carry the track on from one run to the next,
    // across the blue between them, as on the original.
    Repeater {
        model: GameController.boardExtras.leads || []
        Rectangle {
            required property var modelData
            x: modelData[0]; y: modelData[1]; width: modelData[2]; height: modelData[3]
            color: Theme.boardBase
        }
    }

    Repeater {
        model: GameController.squares
        BoardSquare {
            required property var modelData
            sq: modelData
            owner: GameController.owners[modelData.number] !== undefined ? GameController.owners[modelData.number] : -1
            ownerColor: owner >= 0 && GameController.players[owner] ? GameController.players[owner].color : "transparent"
            mortgaged: GameController.mortgages[modelData.number] !== undefined
            ownerDisc: surface.ownerDiscs
            highlighted: hovered || surface.hoveredSquare === modelData.number
                         || surface.pointedSquare === modelData.number
                         || GameController.pendingSquare === modelData.number
            routeMark: {
                const i = surface.route.indexOf(modelData.number)
                return i < 0 ? 0 : i === surface.route.length - 1 ? 2 : 1
            }
            onActivated: (n) => surface.squareActivated(n)
            onFocusRequested: (n) => surface.squareFocusRequested(n)
        }
    }

    // Rule g: the entrance money waiting on an amusement place lies beside
    // it, as the notes do above the square on the real board: a tag just
    // outside the square, on the side away from its number strip.
    Repeater {
        model: GameController.squares.filter(q => q.group === "entertainment")
        Item {
            id: poolTag
            required property var modelData
            readonly property var sq: modelData
            readonly property double pool: GameController.pools[sq.number] || 0
            visible: pool > 0
            // The strip's side in the square's own frame, and the way away
            // from it on the board.
            readonly property string side: sq.stripSide || "bottom"
            readonly property bool across: side === "left" || side === "right"
            readonly property real tx: side === "left" ? -1 : side === "right" ? 1 : 0
            readonly property real ty: side === "top" ? -1 : side === "bottom" ? 1 : 0
            readonly property real r: sq.labelRotation * Math.PI / 180
            readonly property real ux: -(tx * Math.cos(r) - ty * Math.sin(r))
            readonly property real uy: -(tx * Math.sin(r) + ty * Math.cos(r))
            // How far the square reaches from its anchor that way.
            readonly property real reach: {
                let hi = 0
                for (const p of sq.polygon)
                    hi = Math.max(hi, (p.x - sq.anchorX) * ux + (p.y - sq.anchorY) * uy)
                return hi
            }
            width: label.implicitWidth + 12
            height: 15
            x: sq.anchorX + ux * (reach + 3 + height / 2) - width / 2
            y: sq.anchorY + uy * (reach + 3 + height / 2) - height / 2
            // Reads like the square's own print, its long side along the edge.
            rotation: sq.labelRotation + (across ? 90 : 0)
            z: 3

            Rectangle {
                anchors.fill: parent
                radius: height / 2
                color: Theme.stripYellow
                border.color: Theme.ink
                border.width: 1
            }
            Text {
                id: label
                anchors.centerIn: parent
                text: GameController.formatMoney(poolTag.pool)
                font.family: Theme.printFont
                font.pixelSize: 10
                font.bold: true
                color: Theme.ink
            }
        }
    }
}
