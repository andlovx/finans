// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// One square of the board. Geometry comes from board_layout.json via
// GameController.square(); positions are in board units (board is 1000 x 1000).
Shape {
    id: root
    required property var sq
    property int owner: -1
    property color ownerColor: "transparent"
    property bool mortgaged: false // rule c: the deed is turned face down
    property bool ownerDisc: true // false from the driver's seat: a bulb stands there (Board3D)
    property bool highlighted: false
    // On the route a piece walks (from the driver's seat): 1 on the way,
    // 2 where it stops.
    property int routeMark: 0
    readonly property bool hovered: hover.hovered
    signal activated(int number)
    signal focusRequested(int number)

    x: sq.x
    y: sq.y
    width: sq.width
    height: sq.height
    containsMode: Shape.FillContains

    // A card square that moves you on is printed as a move square.
    readonly property color baseColor: sq.movesOn ? Theme.arrowGreen : Theme.squareColor(sq.type, sq.kind)
    readonly property var points: {
        const pts = sq.polygon.map(p => Qt.point(p.x - sq.x, p.y - sq.y))
        pts.push(pts[0])
        return pts
    }
    // This square's piece of the yellow number strip beside the track.
    readonly property var stripPoints: {
        const pts = (sq.strip || []).map(p => Qt.point(p.x - sq.x, p.y - sq.y))
        if (pts.length > 0)
            pts.push(pts[0])
        return pts
    }

    ShapePath {
        fillColor: root.highlighted ? Qt.lighter(root.baseColor, 1.25)
                                    : root.baseColor
        strokeColor: Theme.ink
        strokeWidth: 1.5
        joinStyle: ShapePath.MiterJoin
        PathPolyline { path: root.points }
    }
    ShapePath {
        fillColor: Theme.stripYellow
        strokeColor: root.stripPoints.length > 0 ? Theme.ink : "transparent"
        strokeWidth: 1.5
        joinStyle: ShapePath.MiterJoin
        PathPolyline { path: root.stripPoints }
    }

    Text {
        visible: root.stripPoints.length > 0
        x: root.sq.numberX - root.sq.x - width / 2
        y: root.sq.numberY - root.sq.y - height / 2
        rotation: root.sq.numberRotation
        text: root.sq.number
        font.family: Theme.printFont
        font.pixelSize: root.sq.numberSize * 0.78
        font.bold: true
        color: Theme.ink
    }

    HoverHandler { id: hover }

    // The route: an outline round each square still to pass, and a glow
    // over the one it stops on. Over the print, under the pieces.
    Shape {
        anchors.fill: parent
        visible: root.routeMark > 0
        z: 1
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: root.routeMark === 2 ? Qt.rgba(1, 0.84, 0.25, 0.45) : Qt.rgba(1, 1, 1, 0.16)
            strokeColor: root.routeMark === 2 ? "#ffd23f" : "white"
            strokeWidth: root.routeMark === 2 ? 6 : 3.5
            joinStyle: ShapePath.RoundJoin
            PathPolyline { path: root.points }
        }
    }
    TapHandler {
        onTapped: root.activated(root.sq.number)
        onDoubleTapped: root.focusRequested(root.sq.number)
    }

    // Label box, rotated like the print on the original board.
    Item {
        id: label
        width: root.sq.labelWidth
        height: root.sq.labelHeight
        x: root.sq.labelX - root.sq.x - width / 2
        y: root.sq.labelY - root.sq.y - height / 2
        rotation: root.sq.labelRotation

        SquareFace {
            anchors.fill: parent
            sq: root.sq
        }

        // Mortgaged: the plot is greyed over.
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            visible: root.mortgaged
            radius: 3
            color: Qt.rgba(0.1, 0.1, 0.12, 0.45)
            Text {
                anchors.centerIn: parent
                rotation: -30
                text: qsTr("Mortgaged")
                font.pixelSize: Math.max(5, Math.min(12, parent.width * 0.16))
                font.bold: true
                color: Theme.paper
            }
        }

        // Owner frame
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1.5
            visible: root.owner >= 0
            color: "transparent"
            radius: 3
            border.width: 4
            border.color: root.ownerColor
        }

        // A disc in the owner's colour in the corner, edged dark so that it
        // shows on any square (a yellow owner on a yellow plot).
        Rectangle {
            readonly property real size: Math.max(9, Math.min(16, Math.min(parent.width, parent.height) * 0.24))
            visible: root.owner >= 0 && root.ownerDisc
            width: size
            height: size
            radius: size / 2
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 4
            color: root.ownerColor
            border.width: 2
            border.color: Theme.ink
        }
    }
}
