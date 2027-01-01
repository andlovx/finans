// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import QtQuick3D
import Finans

// A signpost at a square's number strip, beside the track, for the driver's
// seat (Board3D): a post with a sign facing the driver who comes along the
// track, with the square's number and name in its colour, and a band in its
// owner's colour. An owned square flies the owner's pennant at the top of
// the post; a mortgaged one's hangs down. In board units, at the board's
// scale (a square is some 70 across, the driver's eye 12 up).
Node {
    id: post
    required property var sq
    // The way the track comes into the square (degrees on the board, 0
    // right, 90 down): the sign faces back along it.
    property real heading: 0

    readonly property var ownerId: GameController.owners[sq.number]
    readonly property var owner: ownerId !== undefined ? GameController.players[ownerId] : undefined
    readonly property bool mortgaged: GameController.mortgages[sq.number] !== undefined

    readonly property real height_: 30
    // Where it stands on the board: on the number strip, unless the track
    // runs across the strip there.
    property point spot: Qt.point(sq.numberX, sq.numberY)
    // How high the ground it stands on is (the road, from the driver's seat).
    property real base: 0
    position: Qt.vector3d(spot.x, base, spot.y)
    // The camera looking along `heading` turns by -heading - 90; turned
    // the same, the sign's face looks back at it.
    eulerRotation.y: -heading - 90

    // The post, grey metal, and a pole on top when there is a pennant.
    Model {
        source: "#Cylinder" // 100 high, 50 in radius
        y: (post.owner ? post.height_ + 8 : post.height_) / 2
        scale: Qt.vector3d(0.016, (post.owner ? post.height_ + 8 : post.height_) / 100, 0.016)
        materials: PrincipledMaterial {
            baseColor: "#9aa0a8"
            metalness: 0.6
            roughness: 0.4
        }
    }

    // The sign: a 2D item on the post, 360 by 160 pixels, a tenth of a
    // board unit each (36 by 16).
    Node {
        y: post.height_ - 6
        scale: Qt.vector3d(0.1, 0.1, 0.1)
        // In front of the post, on the driver's side.
        z: 1.4
        Rectangle {
            x: -width / 2
            y: -height / 2
            width: 360
            height: 160
            radius: 14
            color: post.sq.movesOn ? Theme.arrowGreen : Theme.squareColor(post.sq.type, post.sq.kind)
            border.color: Theme.ink
            border.width: 6
            antialiasing: true

            Text {
                id: number
                x: 18
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: post.owner ? -12 : 0
                width: 96
                horizontalAlignment: Text.AlignHCenter
                text: post.sq.number
                font.family: Theme.printFont
                font.pixelSize: 74
                font.bold: true
                color: Theme.ink
            }
            Text {
                anchors.left: number.right
                anchors.leftMargin: 10
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: number.verticalCenter
                text: post.sq.name || qsTr("Empty square")
                font.family: Theme.printFont
                font.pixelSize: 30
                font.bold: true
                color: Theme.ink
                wrapMode: Text.WordWrap
                maximumLineCount: 3
                elide: Text.ElideRight
                lineHeight: 0.9
            }
            // The owner's colour along the foot.
            Rectangle {
                visible: post.owner !== undefined
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 6
                height: 30
                radius: 6
                color: post.owner ? post.owner.color : "transparent"
                Text {
                    anchors.centerIn: parent
                    text: post.owner ? post.owner.name + (post.mortgaged ? "  " + Theme.cross : "") : ""
                    font.pixelSize: 22
                    font.bold: true
                    color: "white"
                    style: Text.Outline
                    styleColor: "#80000000"
                }
            }
        }
    }

    // The owner's pennant at the top, flying out from the pole; hanging
    // down when the plot is mortgaged.
    Node {
        visible: post.owner !== undefined
        y: post.height_ + 8
        scale: Qt.vector3d(0.1, 0.1, 0.1)
        z: 0.2
        eulerRotation.z: post.mortgaged ? -75 : 0
        Shape {
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: post.owner ? post.owner.color : "transparent"
                strokeColor: Theme.ink
                strokeWidth: 4
                joinStyle: ShapePath.RoundJoin
                // From the pole out to the right, its tip waving a little.
                startX: 0; startY: 0
                PathQuad { x: 140; y: 34; controlX: 80; controlY: 4 }
                PathQuad { x: 0; y: 76; controlX: 70; controlY: 72 }
                PathLine { x: 0; y: 0 }
            }
        }
    }
}
