// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Takes the pictures of the pieces (resources/markers) from their 3D
// models, on a clear background, and quits. Run by
// `finans --render-markers <dir>` (see docs/DEVELOPMENT.md), which makes a
// folder <id> in it for each piece, holding:
//
// - side.png: seen from the side and a little above, facing left, filling
//   the picture, glossy: for player cards, the lobby and dialogs;
// - top.png: seen from straight above, facing right, framed like the 3D
//   piece on the flat board, in a square so that it can be turned any way;
// - e.png, s.png, w.png and n.png: seen from 52 degrees above heading right,
//   down, left and up, framed like the 3D piece on the tilted board.
//
// The last five are for the board when it cannot draw in 3D (PlayerMarker).
// So are the pictures of the buildings in the folder buildings, with their
// shadows: house_top.png from straight above, facing down the board, and
// house_e.png to house_n.png seen from 52 degrees above facing right, down,
// left and up; the same for shop and factory (BuildingPiece).
Window {
    id: studio
    property string outputDir: "."

    // A side view is four times the size the pictures were once drawn at
    // (122 by 68). Per kind of piece: its length, width and height in model
    // units, and how high its middle is.
    readonly property size sidePicture: Qt.size(488, 272)
    readonly property var sizes: ({
        car: { length: 101, width: 44, height: 41, middle: 20 },
        train: { length: 102, width: 42, height: 56, middle: 28 },
        boat: { length: 172, width: 37, height: 52, middle: 22 },
        plane: { length: 133, width: 92, height: 37, middle: 24 }
    })
    readonly property real sideElevation: 20
    readonly property real sideHeading: 165
    // The board views: as PlayerMarker shows a 3D piece at its smallest,
    // four times over.
    readonly property real boardScale: 4
    readonly property var directions: [["e", 0], ["s", 90], ["w", 180], ["n", 270]]
    readonly property var buildings: ["house", "shop", "factory"]

    // Everything to render: one entry per picture.
    readonly property var jobs: {
        const out = []
        const markers = GameController.markers
        for (let i = 0; i < markers.length; ++i) {
            const m = markers[i]
            const kind = m.id.split("_")[0]
            const d = sizes[kind]
            const rad = sideElevation * Math.PI / 180
            const turn = (180 - sideHeading) * Math.PI / 180
            // Fill nine tenths of the side view, whichever way is tighter.
            const across = d.length * Math.cos(turn) + d.width * Math.sin(turn)
            const upDown = d.height * Math.cos(rad) + (d.width * Math.cos(turn) + d.length * Math.sin(turn)) * Math.sin(rad)
            out.push({ file: m.id + "/side", glossy: true, kind: kind, color: m.color, heading: sideHeading, elevation: sideElevation,
                       width: sidePicture.width, height: sidePicture.height, centre: d.middle,
                       magnification: Math.min(sidePicture.width * 0.92 / across, sidePicture.height * 0.9 / upDown) })
            const large = kind === "boat" || kind === "plane"
            // From straight above, facing right, room to turn any way.
            const square = (large ? 120 : 84) * boardScale
            out.push({ file: m.id + "/top", kind: kind, color: m.color, heading: 0, elevation: 90,
                       width: square, height: square, centre: 20, magnification: 0.5 * boardScale })
            for (const [suffix, heading] of directions) {
                out.push({ file: m.id + "/" + suffix, kind: kind, color: m.color, heading: heading, elevation: 52,
                           width: (large ? 120 : 84) * boardScale, height: (large ? 100 : 72) * boardScale,
                           centre: 20, magnification: 0.5 * boardScale })
            }
        }
        for (const b of buildings) {
            out.push({ file: "buildings/" + b + "_top", kind: b, color: Theme.buildingColor(b), heading: 0,
                       elevation: 90, width: 72 * boardScale, height: 72 * boardScale, centre: 20,
                       magnification: 0.5 * boardScale, shadow: true })
            for (const [suffix, heading] of directions) {
                out.push({ file: "buildings/" + b + "_" + suffix, kind: b, color: Theme.buildingColor(b), heading: heading,
                           elevation: 52, width: 72 * boardScale, height: 72 * boardScale, centre: 20,
                           magnification: 0.5 * boardScale, shadow: true })
            }
        }
        return out
    }

    width: 2400
    height: 8000
    color: "transparent"
    visible: true

    Flow {
        anchors.fill: parent
        Repeater {
            id: pieces
            model: studio.jobs
            Marker3D {
                required property var modelData
                width: modelData.width
                height: modelData.height
                kind: modelData.kind
                color: modelData.color
                heading: modelData.heading
                elevation: modelData.elevation
                centre: modelData.centre
                magnification: modelData.magnification
                shadowVisible: modelData.shadow === true
                glossy: modelData.glossy === true
            }
        }
    }

    // Grab one picture after the other once they have been drawn.
    property int next: 0
    function grabNext() {
        if (next >= pieces.count) {
            Qt.exit(0)
            return
        }
        const item = pieces.itemAt(next)
        const file = outputDir + "/" + item.modelData.file + ".png"
        item.grabToImage(function (result) {
            if (!result.saveToFile(file)) {
                console.warn("Could not save", file)
                Qt.exit(1)
                return
            }
            ++studio.next
            studio.grabNext()
        })
    }
    Timer {
        running: true
        interval: 2000
        onTriggered: studio.grabNext()
    }
}
