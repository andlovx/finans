// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The flat board: the printed board (BoardSurface) as an item, scaled and
// moved by the board view's camera (`boardView`), leaned back by a
// perspective rotation when tilted. The pieces (Piece2D) and buildings
// (Building2D) stand on it, each its own 3D view or picture, made to stand
// upright on the tilted board (upright()). Works without a 3D graphics API.
// The pieces stand where the board view's walkers (PieceWalker) are.
//
// Offers the board view what Board3D does: boardPointAt(), `surface` and
// `surfaceRect` for the minimap, and the square signals.
Item {
    id: flat
    required property Item boardView

    // The printed board's item, for the minimap, and its part to show.
    readonly property Item surface: board
    readonly property rect surfaceRect: Qt.rect(0, 0, 1000, 1000)

    // A tap on a square, and a double tap.
    signal squareActivated(int number)
    signal squareFocusRequested(int number)

    // The board point under view point (px, py). On the tilted board as if
    // it lay flat, as the camera's moves are reckoned.
    function boardPointAt(px, py) {
        const v = boardView
        return Qt.point(v.shownX + (px - width / 2) / v.zoomX, v.shownY + (py - height / 2) / v.zoomY)
    }

    // The tilted board's perspective leans and squashes what stands on it,
    // the more so the further it is from the middle of the view. A piece or
    // building standing at board point (bx, by), its base at (cx, cy) in its
    // own item, stands upright on the screen, at the board's scale across,
    // with this matrix as its transform: it undoes the perspective's local
    // effect there, measured by mapping two nearby points.
    function upright(bx, by, cx, cy) {
        // The mapping depends on these (read here so that bindings follow).
        const v = boardView
        const angle = v.tiltAngle
        const camera = [v.shownX, v.shownY, v.zoomX, v.zoomY, width, height]
        if (angle === 0)
            return Qt.matrix4x4()
        const p = board.mapToItem(flat, bx, by)
        const px = board.mapToItem(flat, bx + 1, by)
        const py = board.mapToItem(flat, bx, by + 1)
        const a = px.x - p.x, c = px.y - p.y, b = py.x - p.x, d = py.y - p.y
        const det = a * d - b * c
        if (Math.abs(det) < 1e-9)
            return Qt.matrix4x4()
        const k = Math.hypot(a, c) / det
        const m00 = k * d, m01 = -k * b, m10 = -k * c, m11 = k * a
        return Qt.matrix4x4(m00, m01, 0, cx - m00 * cx - m01 * cy,
                            m10, m11, 0, cy - m10 * cx - m11 * cy,
                            0, 0, 1, 0,
                            0, 0, 0, 1)
    }

    Item {
        id: tiltLayer
        anchors.fill: parent
        transform: Rotation {
            origin.x: tiltLayer.width / 2
            origin.y: tiltLayer.height / 2
            axis { x: 1; y: 0; z: 0 }
            angle: flat.boardView.tiltAngle
        }

        Item {
            id: board
            readonly property Item view: flat.boardView
            width: 1000
            height: 1000
            transform: Scale { xScale: board.view.zoomX; yScale: board.view.zoomY }
            x: flat.width / 2 - view.shownX * view.zoomX
            y: flat.height / 2 - view.shownY * view.zoomY

            BoardSurface {
                onSquareActivated: (n) => flat.squareActivated(n)
                onSquareFocusRequested: (n) => flat.squareFocusRequested(n)
            }

            // A house, shop or factory stands on the plot, on the drawing of
            // the buildings next to the number strip (see PlotFace). Drawn
            // after all squares so that no square covers it, and before the
            // pieces, which pass over it.
            Repeater {
                model: board.view.squareData
                Building2D {
                    id: built
                    required property var modelData
                    visible: GameController.buildings[modelData.number] !== undefined && !!modelData.building
                    readonly property var spot: board.view.buildingSpot(modelData)
                    readonly property real size: spot.size
                    // Its base: so that the building covers the middle of the
                    // drawing. Seen from the side on the tilted board it rises
                    // up the screen from its base, so the base is lower.
                    readonly property point base: Qt.point(spot.x, spot.y + 10.5 * Math.cos(elevation * Math.PI / 180) * scale)
                    kind: modelData.building || "house"
                    heading: modelData.labelRotation
                    tiltAngle: board.view.tiltAngle
                    glossy: board.view.glossyPieces
                    pictures: !board.view.pieces3D
                    detail: board.view.shownZoom * Screen.devicePixelRatio
                    x: base.x - width / 2
                    y: base.y - height / 2
                    // The house model is about 46 units wide, 23 pixels at
                    // its natural size.
                    scale: size / 23
                    // They keep their shape on a stretched board, as the
                    // pieces do, and stand upright on the tilted one.
                    transform: [
                        Scale {
                            origin.x: built.width / 2
                            origin.y: built.height / 2
                            xScale: 1 / board.view.shownFillX
                            yScale: 1 / board.view.shownFillY
                        },
                        Matrix4x4 { matrix: flat.upright(built.base.x, built.base.y, built.width / 2, built.height / 2) }
                    ]
                }
            }

            Repeater {
                model: board.view.walkerCount
                Piece2D {
                    id: piece
                    required property int index
                    walker: board.view.walkerAt(index)
                    // The pieces keep their shape on a stretched board.
                    transform: Scale {
                        origin.x: piece.width / 2
                        origin.y: piece.height / 2
                        xScale: 1 / board.view.shownFillX
                        yScale: 1 / board.view.shownFillY
                    }
                    tiltAngle: board.view.tiltAngle
                    upright: flat.upright(walker.centerX, walker.centerY, width / 2, height / 2)
                    glossy: board.view.glossyPieces
                    pictures: !board.view.pieces3D
                    detail: board.view.shownZoom * Screen.devicePixelRatio
                }
            }
        }
    }
}
