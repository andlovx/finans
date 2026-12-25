// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// The room the board lies in, seen from the driver's seat (Board3D): the
// table under the board, as large as it, its chairs, the rug and the plank floor far
// below, wallpapered walls with an evening window, a bookcase, a door, a
// sideboard with a radio, a sofa, pictures, and the lamp over the table.
//
// In board units, the board's own scale: the board is 1000 across, about
// 50 cm, so a centimetre is 20 units. The table top is level with the
// board (y 0), 75 cm over the floor; the board's middle is at (500, 500).
Node {
    id: room

    readonly property real cm: 20
    readonly property real floorY: -75 * cm
    readonly property real ceilingY: floorY + 250 * cm
    // The room, 500 by 420 cm, with the table a little off its middle.
    readonly property real left: 500 - 260 * cm
    readonly property real right: 500 + 240 * cm
    readonly property real back: 500 - 190 * cm
    readonly property real front: 500 + 230 * cm
    readonly property real midX: (left + right) / 2
    readonly property real midZ: (back + front) / 2
    // The table top: the board's size, its rim included, so nothing shows
    // round the board.
    readonly property real tableW: 1028
    readonly property real tableD: 1028

    // Kept dim, so the room stays in the background of the game: lit
    // surfaces at this share of their colour, glowing ones (the window, the
    // lamps) at a little more.
    readonly property real shade: 0.25
    readonly property real glowShade: 0.32
    function tone(c) { return Qt.darker(c, 1 / shade) }
    function glow(c) { return Qt.darker(c, 1 / glowShade) }

    readonly property color wood: "#4e3a2c"
    readonly property color darkWood: "#2e241d"

    // A box: its middle, its size and its colour.
    component Box: Model {
        id: box
        property vector3d at
        property vector3d size: Qt.vector3d(100, 100, 100)
        property color color: "white"
        property real rough: 0.7
        // Shown in its own colour, whatever the light (the lamps shine
        // down, so a ceiling would be dark).
        property bool unlit: false
        source: "#Cube" // 100 units each way
        position: at
        scale: Qt.vector3d(size.x / 100, size.y / 100, size.z / 100)
        materials: PrincipledMaterial {
            lighting: box.unlit ? PrincipledMaterial.NoLighting : PrincipledMaterial.FragmentLighting
            baseColor: box.unlit ? room.glow(box.color) : room.tone(box.color)
            roughness: box.rough
        }
    }
    // A flat picture on a wall or the floor: a texture drawn from an item,
    // made inside the texture (an item made elsewhere and handed to it once
    // it is in the window makes Qt warn).
    component Panel: Model {
        id: panel
        property real w: 100
        property real h: 100
        property Component picture
        property bool glows: false
        property real tilesU: 1
        property real tilesV: 1
        source: "#Rectangle" // 100 units square, facing +z
        scale: Qt.vector3d(w / 100, h / 100, 1)
        materials: PrincipledMaterial {
            lighting: panel.glows ? PrincipledMaterial.NoLighting : PrincipledMaterial.FragmentLighting
            roughness: 0.9
            // Tints the picture.
            baseColor: panel.glows ? room.glow("white") : room.tone("white")
            baseColorMap: Texture {
                sourceItem: Loader { sourceComponent: panel.picture }
                generateMipmaps: true
                mipFilter: Texture.Linear
                scaleU: panel.tilesU
                scaleV: panel.tilesV
                tilingModeHorizontal: Texture.Repeat
                tilingModeVertical: Texture.Repeat
            }
        }
    }

    // ---- Floor, rug and ceiling ------------------------------------------

    Panel {
        position: Qt.vector3d(room.midX, room.floorY, room.midZ)
        eulerRotation.x: -90
        w: room.right - room.left
        h: room.front - room.back
        // Oak planks, 15 cm wide, along the room.
        tilesU: w / (60 * room.cm)
        tilesV: h / (60 * room.cm)
        picture: Component {
            Rectangle {
                width: 512; height: 512
                color: "#6c675f"
                Repeater {
                    model: 4
                    Rectangle {
                        required property int index
                        y: index * 128
                        width: 512; height: 128
                        color: ["#6f6a62", "#66625b", "#757067", "#6b665e"][index]
                        // The seams: along the plank and its ends, staggered.
                        Rectangle { width: parent.width; height: 3; color: "#3e3b37" }
                        Rectangle { x: (index * 197) % 512; width: 3; height: parent.height; color: "#3e3b37" }
                        Repeater {
                            model: 5
                            Rectangle {
                                required property int index
                                x: (index * 113 + parent.y * 0.7) % 512
                                y: 20 + index * 21
                                width: 90 + index * 17; height: 2
                                color: "#5c5852"
                                opacity: 0.5
                            }
                        }
                    }
                }
            }
        }
    }
    // The rug under the table, 240 by 170 cm.
    Panel {
        position: Qt.vector3d(500, room.floorY + 2, 500)
        eulerRotation.x: -90
        w: 240 * room.cm
        h: 170 * room.cm
        picture: Component {
            Rectangle {
                width: 1024; height: 724
                color: "#22344f"
                Rectangle {
                    anchors.fill: parent; anchors.margins: 40
                    color: "transparent"; border.color: "#d9b46a"; border.width: 14
                }
                Rectangle {
                    anchors.fill: parent; anchors.margins: 90
                    color: "#1b2a40"; border.color: "#7a2e45"; border.width: 22
                }
                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        width: 120; height: 120
                        rotation: 45
                        x: 512 - 60 + (index - 1) * 260; y: 362 - 60
                        color: index === 1 ? "#d9b46a" : "#3d7a86"
                        Rectangle { anchors.centerIn: parent; width: 50; height: 50; color: "#1b2a40" }
                    }
                }
            }
        }
    }
    Box {
        at: Qt.vector3d(room.midX, room.ceilingY + 10, room.midZ)
        size: Qt.vector3d(room.right - room.left, 20, room.front - room.back)
        color: "#5d6670"
        unlit: true
    }

    // ---- Walls ------------------------------------------------------------

    // Wallpaper: faint stripes and small flowers, in tiles 50 cm wide.
    component Wallpaper: Rectangle {
        width: 256; height: 256
        color: "#5e7a88"
        Repeater {
            model: 4
            Rectangle {
                required property int index
                x: index * 64 + 30; width: 4; height: 256
                color: "#56707d"
            }
        }
        Repeater {
            model: 8
            Rectangle {
                required property int index
                x: (index % 4) * 64 + (index < 4 ? 0 : 32) - 5
                y: (index < 4 ? 50 : 178) - 5
                width: 10; height: 10; radius: 5
                color: index % 2 ? "#c9a75c" : "#8fa7b0"
            }
        }
    }
    component Wall: Node {
        id: wall
        // The wall's width; it faces +z, its foot at the floor.
        property real w: 1000
        Panel {
            y: (room.ceilingY - room.floorY) / 2
            w: wall.w
            h: room.ceilingY - room.floorY
            tilesU: w / (50 * room.cm)
            tilesV: h / (50 * room.cm)
            picture: Component { Wallpaper {} }
        }
        // The skirting board, 10 cm.
        Box {
            at: Qt.vector3d(0, 5 * room.cm, 0.75 * room.cm)
            size: Qt.vector3d(wall.w, 10 * room.cm, 1.5 * room.cm)
            color: "#dfe3e6"
        }
    }
    // Each wall's middle at the floor, turned to face into the room.
    Wall { position: Qt.vector3d(room.midX, room.floorY, room.back); w: room.right - room.left }
    Wall { position: Qt.vector3d(room.midX, room.floorY, room.front); eulerRotation.y: 180; w: room.right - room.left }
    Wall { position: Qt.vector3d(room.left, room.floorY, room.midZ); eulerRotation.y: 90; w: room.front - room.back }
    Wall { position: Qt.vector3d(room.right, room.floorY, room.midZ); eulerRotation.y: -90; w: room.front - room.back }

    // ---- The window, in the back wall: an evening town ------------------

    Node {
        position: Qt.vector3d(500, room.floorY + 90 * room.cm, room.back + 2)
        readonly property real w: 140 * room.cm
        readonly property real h: 130 * room.cm
        Panel {
            y: parent.h / 2
            w: parent.w
            h: parent.h
            glows: true
            picture: Component {
                Item {
                    width: 512; height: 476
                    Rectangle {
                        anchors.fill: parent
                        gradient: Gradient {
                            GradientStop { position: 0; color: "#2c3f66" }
                            GradientStop { position: 0.55; color: "#5d80ae" }
                            GradientStop { position: 0.8; color: "#e9a690" }
                            GradientStop { position: 1; color: "#f2c3a9" }
                        }
                    }
                    Skyline {
                        x: 0; y: parent.height * 0.45
                        width: parent.width; height: parent.height * 0.55
                        blueEnd: 0
                        seed: 11
                    }
                }
            }
        }
        // The frame and the bars, white paint.
        Box { at: Qt.vector3d(0, parent.h + 3 * room.cm, 4 * room.cm); size: Qt.vector3d(parent.w + 12 * room.cm, 6 * room.cm, 8 * room.cm); color: "#e6e9ec" }
        Box { at: Qt.vector3d(0, -3 * room.cm, 8 * room.cm); size: Qt.vector3d(parent.w + 20 * room.cm, 6 * room.cm, 16 * room.cm); color: "#e6e9ec" }
        Box { at: Qt.vector3d(-parent.w / 2 - 3 * room.cm, parent.h / 2, 4 * room.cm); size: Qt.vector3d(6 * room.cm, parent.h, 8 * room.cm); color: "#e6e9ec" }
        Box { at: Qt.vector3d(parent.w / 2 + 3 * room.cm, parent.h / 2, 4 * room.cm); size: Qt.vector3d(6 * room.cm, parent.h, 8 * room.cm); color: "#e6e9ec" }
        Box { at: Qt.vector3d(0, parent.h / 2, 2 * room.cm); size: Qt.vector3d(4 * room.cm, parent.h, 3 * room.cm); color: "#e6e9ec" }
        Box { at: Qt.vector3d(0, parent.h * 0.62, 2 * room.cm); size: Qt.vector3d(parent.w, 3 * room.cm, 3 * room.cm); color: "#e6e9ec" }
        // A plant on the sill.
        Box { at: Qt.vector3d(parent.w * 0.3, 7 * room.cm, 8 * room.cm); size: Qt.vector3d(14 * room.cm, 14 * room.cm, 14 * room.cm); color: "#a5523a" }
        Model {
            source: "#Sphere"
            position: Qt.vector3d(parent.w * 0.3, 26 * room.cm, 8 * room.cm)
            scale: Qt.vector3d(0.3 * room.cm, 0.3 * room.cm, 0.3 * room.cm)
            materials: PrincipledMaterial { baseColor: room.tone("#3f6b3a"); roughness: 0.8 }
        }
        // Curtains, either side.
        Repeater3D {
            model: [-1, 1]
            Box {
                required property var modelData
                at: Qt.vector3d(modelData * (70 * room.cm + 28 * room.cm), 55 * room.cm, 6 * room.cm)
                size: Qt.vector3d(40 * room.cm, 190 * room.cm, 6 * room.cm)
                color: "#8a3550"
                rough: 0.95
            }
        }
    }

    // ---- The table and the chairs -----------------------------------------

    Node {
        position: Qt.vector3d(500, 0, 500)
        // The top, 3.5 cm thick, its upper face just under the board.
        Box {
            at: Qt.vector3d(0, -0.5 - 1.75 * room.cm, 0)
            size: Qt.vector3d(room.tableW, 3.5 * room.cm, room.tableD)
            color: Theme.table
            rough: 0.55
        }
        // The rails under it and the legs.
        Box { at: Qt.vector3d(0, -9 * room.cm, room.tableD / 2 - 6 * room.cm); size: Qt.vector3d(room.tableW - 16 * room.cm, 10 * room.cm, 2.5 * room.cm); color: room.darkWood }
        Box { at: Qt.vector3d(0, -9 * room.cm, -room.tableD / 2 + 6 * room.cm); size: Qt.vector3d(room.tableW - 16 * room.cm, 10 * room.cm, 2.5 * room.cm); color: room.darkWood }
        Repeater3D {
            model: [[-1, -1], [1, -1], [1, 1], [-1, 1]]
            Box {
                required property var modelData
                at: Qt.vector3d(modelData[0] * (room.tableW / 2 - 9 * room.cm), room.floorY / 2 - 2 * room.cm,
                                modelData[1] * (room.tableD / 2 - 9 * room.cm))
                size: Qt.vector3d(6 * room.cm, -room.floorY - 4 * room.cm, 6 * room.cm)
                color: room.darkWood
            }
        }
        // A chair at each side, pulled out a little.
        Repeater3D {
            model: [0, 90, 180, 270]
            Node {
                id: chair
                required property var modelData
                readonly property real seatY: room.floorY + 46 * room.cm
                readonly property real a: modelData * Math.PI / 180
                readonly property real out: room.tableD / 2 + 22 * room.cm
                position: Qt.vector3d(Math.sin(a) * out, 0, Math.cos(a) * out)
                eulerRotation.y: modelData
                Box { at: Qt.vector3d(0, chair.seatY - 2 * room.cm, 0); size: Qt.vector3d(44 * room.cm, 4 * room.cm, 42 * room.cm); color: room.wood }
                // The seat's cushion.
                Box { at: Qt.vector3d(0, chair.seatY + 1.5 * room.cm, 1 * room.cm); size: Qt.vector3d(40 * room.cm, 3 * room.cm, 38 * room.cm); color: "#2f4f5e"; rough: 0.95 }
                Repeater3D {
                    model: [[-1, -1], [1, -1], [1, 1], [-1, 1]]
                    Box {
                        required property var modelData
                        // The back legs go on up into the back.
                        readonly property bool rear: modelData[1] > 0
                        readonly property real top: rear ? chair.seatY + 46 * room.cm : chair.seatY - 4 * room.cm
                        at: Qt.vector3d(modelData[0] * 19 * room.cm, (room.floorY + top) / 2, modelData[1] * 18 * room.cm)
                        size: Qt.vector3d(4 * room.cm, top - room.floorY, 4 * room.cm)
                        color: room.wood
                    }
                }
                Repeater3D {
                    model: [0.55, 0.8, 1.0]
                    Box {
                        required property var modelData
                        at: Qt.vector3d(0, chair.seatY + modelData * 44 * room.cm, 18 * room.cm)
                        size: Qt.vector3d(38 * room.cm, (modelData === 1.0 ? 7 : 3) * room.cm, 2.5 * room.cm)
                        color: room.wood
                    }
                }
            }
        }
    }

    // ---- The lamp over the table ------------------------------------------

    Node {
        position: Qt.vector3d(500, 70 * room.cm, 500)
        Box {
            at: Qt.vector3d(0, (room.ceilingY - parent.y) / 2, 0)
            size: Qt.vector3d(0.6 * room.cm, room.ceilingY - parent.y, 0.6 * room.cm)
            color: "#222222"
        }
        // The shade, brass, and the bulb glowing under it.
        Model {
            source: "#Cone" // 100 high, 50 in radius, its point up
            position: Qt.vector3d(0, 12 * room.cm, 0)
            scale: Qt.vector3d(0.4 * room.cm, 0.24 * room.cm, 0.4 * room.cm)
            // Lit from the bulb inside: shown glowing.
            materials: PrincipledMaterial {
                lighting: PrincipledMaterial.NoLighting
                baseColor: room.glow("#c99a4c")
                cullMode: Material.NoCulling
            }
        }
        Model {
            source: "#Sphere"
            position: Qt.vector3d(0, 3 * room.cm, 0)
            scale: Qt.vector3d(0.12 * room.cm, 0.12 * room.cm, 0.12 * room.cm)
            materials: PrincipledMaterial {
                lighting: PrincipledMaterial.NoLighting
                baseColor: room.glow("#fff2c8")
            }
        }
    }

    // ---- Along the left wall: a bookcase and a picture --------------------

    Node {
        position: Qt.vector3d(room.left, room.floorY, 500 - 40 * room.cm)
        eulerRotation.y: 90
        readonly property real w: 100 * room.cm
        readonly property real h: 200 * room.cm
        readonly property real d: 32 * room.cm
        // The case: back, sides, top and five shelves.
        Box { at: Qt.vector3d(0, parent.h / 2, 1 * room.cm); size: Qt.vector3d(parent.w, parent.h, 2 * room.cm); color: room.darkWood }
        Box { at: Qt.vector3d(-parent.w / 2, parent.h / 2, parent.d / 2); size: Qt.vector3d(2.5 * room.cm, parent.h, parent.d); color: room.wood }
        Box { at: Qt.vector3d(parent.w / 2, parent.h / 2, parent.d / 2); size: Qt.vector3d(2.5 * room.cm, parent.h, parent.d); color: room.wood }
        Repeater3D {
            model: 6
            Box {
                required property int index
                at: Qt.vector3d(0, 4 * room.cm + index * 39 * room.cm, 0 + 16 * room.cm)
                size: Qt.vector3d(100 * room.cm, 2.5 * room.cm, 32 * room.cm)
                color: room.wood
            }
        }
        // The books, the same every time.
        Repeater3D {
            model: {
                const out = []
                let seed = 5
                function rnd() { seed = (seed * 9301 + 49297) % 233280; return seed / 233280 }
                const colours = ["#7a2e2a", "#2f4f5e", "#3f6b3a", "#b08a3c", "#5a3b6a", "#c9b38a", "#8a4a2a", "#24324a"]
                for (let shelf = 0; shelf < 5; ++shelf) {
                    let x = -47
                    while (true) {
                        const t = 2.5 + rnd() * 3.5
                        if (x + t > 47)
                            break
                        if (rnd() < 0.08) { x += 6; continue }
                        out.push({ x: x + t / 2, t: t, h: 22 + rnd() * 12, d: 18 + rnd() * 6,
                                   shelf: shelf, color: colours[Math.floor(rnd() * colours.length)] })
                        x += t + 0.2
                    }
                }
                return out
            }
            Box {
                required property var modelData
                at: Qt.vector3d(modelData.x * room.cm, (5.25 + modelData.shelf * 39 + modelData.h / 2) * room.cm,
                                (4 + modelData.d / 2) * room.cm)
                size: Qt.vector3d(modelData.t * room.cm, modelData.h * room.cm, modelData.d * room.cm)
                color: modelData.color
                rough: 0.85
            }
        }
    }
    // A painting: a lake among pine woods, in a gilt frame.
    component Painting: Node {
        id: painting
        property real w: 60 * room.cm
        property real h: 45 * room.cm
        property Component picture
        // The frame: gilt, unless told otherwise, and how wide.
        property color frame: "#a8873e"
        property real frameWidth: 4 * room.cm
        Box { at: Qt.vector3d(0, 0, 1.5 * room.cm); size: Qt.vector3d(painting.w + 2 * painting.frameWidth, painting.h + 2 * painting.frameWidth, 3 * room.cm); color: painting.frame; rough: 0.4 }
        Panel { z: 3.2 * room.cm; w: painting.w; h: painting.h; picture: painting.picture }
    }
    Painting {
        position: Qt.vector3d(room.left, room.floorY + 150 * room.cm, 500 + 80 * room.cm)
        eulerRotation.y: 90
        picture: Component {
            Item {
                width: 400; height: 300
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0; color: "#9fb8c8" }
                        GradientStop { position: 0.55; color: "#e6d6b0" }
                        GradientStop { position: 0.56; color: "#4d6f7c" }
                        GradientStop { position: 1; color: "#2c4a55" }
                    }
                }
                Repeater {
                    model: 9
                    Rectangle {
                        required property int index
                        readonly property real s: 40 + (index * 37) % 50
                        x: (index < 5 ? index * 30 : 270 + (index - 5) * 32)
                        y: 168 - s
                        width: 26; height: s
                        radius: 3
                        color: index % 2 ? "#2d4a2a" : "#38582f"
                    }
                }
            }
        }
    }

    // ---- Along the right wall: the door and the sideboard -----------------

    Node {
        position: Qt.vector3d(room.right, room.floorY, 500 + 120 * room.cm)
        eulerRotation.y: -90
        readonly property real w: 80 * room.cm
        readonly property real h: 205 * room.cm
        Box { at: Qt.vector3d(0, parent.h / 2, 1.5 * room.cm); size: Qt.vector3d(parent.w, parent.h, 3 * room.cm); color: "#cfd3d6" }
        // Its panels, the frame and the handle.
        Repeater3D {
            model: [0.3, 0.72]
            Box {
                required property var modelData
                at: Qt.vector3d(0, modelData * 205 * room.cm, 3.5 * room.cm)
                size: Qt.vector3d(56 * room.cm, 70 * room.cm, 1 * room.cm)
                color: "#c2c7cb"
            }
        }
        Box { at: Qt.vector3d(0, parent.h + 4 * room.cm, 1.5 * room.cm); size: Qt.vector3d(parent.w + 16 * room.cm, 8 * room.cm, 3 * room.cm); color: "#e6e9ec" }
        Box { at: Qt.vector3d(-parent.w / 2 - 4 * room.cm, parent.h / 2, 1.5 * room.cm); size: Qt.vector3d(8 * room.cm, parent.h, 3 * room.cm); color: "#e6e9ec" }
        Box { at: Qt.vector3d(parent.w / 2 + 4 * room.cm, parent.h / 2, 1.5 * room.cm); size: Qt.vector3d(8 * room.cm, parent.h, 3 * room.cm); color: "#e6e9ec" }
        Box { at: Qt.vector3d(parent.w / 2 - 8 * room.cm, 100 * room.cm, 6 * room.cm); size: Qt.vector3d(12 * room.cm, 2 * room.cm, 3 * room.cm); color: "#c8a24a"; rough: 0.3 }
    }
    Node {
        id: sideboard
        position: Qt.vector3d(room.right, room.floorY, 500 - 60 * room.cm)
        eulerRotation.y: -90
        readonly property real w: 150 * room.cm
        readonly property real h: 80 * room.cm
        readonly property real d: 45 * room.cm
        Box { at: Qt.vector3d(0, parent.h / 2 + 6 * room.cm, parent.d / 2); size: Qt.vector3d(parent.w, parent.h - 12 * room.cm, parent.d); color: room.wood; rough: 0.5 }
        Box { at: Qt.vector3d(0, parent.h + 1, parent.d / 2 + 1 * room.cm); size: Qt.vector3d(parent.w + 4 * room.cm, 3 * room.cm, parent.d + 2 * room.cm); color: room.darkWood; rough: 0.45 }
        // Its doors' edges and the feet.
        Repeater3D {
            model: [-1, 0, 1]
            Box {
                required property var modelData
                at: Qt.vector3d(modelData * 50 * room.cm, sideboard.h / 2 + 6 * room.cm, sideboard.d + 0.3 * room.cm)
                size: Qt.vector3d(1 * room.cm, sideboard.h - 16 * room.cm, 1 * room.cm)
                color: room.darkWood
            }
        }
        Repeater3D {
            model: [[-1, -1], [1, -1], [1, 1], [-1, 1]]
            Box {
                required property var modelData
                at: Qt.vector3d(modelData[0] * 68 * room.cm, 3 * room.cm, sideboard.d / 2 + modelData[1] * 18 * room.cm)
                size: Qt.vector3d(3 * room.cm, 6 * room.cm, 3 * room.cm)
                color: room.darkWood
            }
        }
        // The radio: a cabinet with a cloth front and a lit dial.
        Box { at: Qt.vector3d(-35 * room.cm, parent.h + 18 * room.cm, 20 * room.cm); size: Qt.vector3d(50 * room.cm, 32 * room.cm, 24 * room.cm); color: "#6a4224"; rough: 0.35 }
        Box { at: Qt.vector3d(-42 * room.cm, parent.h + 20 * room.cm, 32.2 * room.cm); size: Qt.vector3d(30 * room.cm, 22 * room.cm, 0.6 * room.cm); color: "#c9b38a"; rough: 0.95 }
        Model {
            source: "#Rectangle"
            position: Qt.vector3d(-19 * room.cm, parent.h + 26 * room.cm, 32.4 * room.cm)
            scale: Qt.vector3d(0.1 * room.cm, 0.06 * room.cm, 1)
            materials: PrincipledMaterial { lighting: PrincipledMaterial.NoLighting; baseColor: room.glow("#f4d98a") }
        }
        // A vase with flowers.
        Model {
            source: "#Cylinder"
            position: Qt.vector3d(35 * room.cm, parent.h + 13 * room.cm, 22 * room.cm)
            scale: Qt.vector3d(0.14 * room.cm, 0.24 * room.cm, 0.14 * room.cm)
            materials: PrincipledMaterial { baseColor: room.tone("#2f4f5e"); roughness: 0.2 }
        }
        Repeater3D {
            model: [[-4, 0, "#d9534f"], [3, 2, "#f0c040"], [0, -3, "#e8e0f0"], [5, -2, "#d9534f"]]
            Model {
                required property var modelData
                source: "#Sphere"
                position: Qt.vector3d((35 + modelData[0]) * room.cm, sideboard.h + 40 * room.cm, (22 + modelData[1]) * room.cm)
                scale: Qt.vector3d(0.12 * room.cm, 0.12 * room.cm, 0.12 * room.cm)
                materials: PrincipledMaterial { baseColor: room.tone(modelData[2]); roughness: 0.8 }
            }
        }
    }

    // Over the sideboard, pop art: four prints of a die in loud colours,
    // screen-printed a little out of register (a made-up piece in the
    // manner of the 1960s, not a copy of any real work).
    Painting {
        position: Qt.vector3d(room.right, room.floorY + 150 * room.cm, 500 - 60 * room.cm)
        eulerRotation.y: -90
        w: 84 * room.cm
        h: 84 * room.cm
        frame: "#151515"
        frameWidth: 1.5 * room.cm
        picture: Component {
            Grid {
                width: 512; height: 512
                columns: 2
                Repeater {
                    // Ground, die and pips for each print; the pips it shows.
                    model: [
                        { ground: "#ff4f9a", die: "#ffe14a", pip: "#1b3fd1", face: 5 },
                        { ground: "#1fc7c1", die: "#ff7a1f", pip: "#7a1fa8", face: 3 },
                        { ground: "#ffd21f", die: "#e8247a", pip: "#14a05a", face: 6 },
                        { ground: "#7b4dff", die: "#9cf04a", pip: "#ff3b30", face: 2 }
                    ]
                    Rectangle {
                        id: diePrint
                        required property var modelData
                        required property int index
                        width: 256; height: 256
                        color: modelData.ground
                        // Which of the nine pip places (row by row) a face uses.
                        readonly property var spots: ({ 2: [0, 8], 3: [0, 4, 8], 5: [0, 2, 4, 6, 8],
                                                        6: [0, 2, 3, 5, 6, 8] })[modelData.face]
                        // The colour, laid down off the black: each print a
                        // little differently.
                        readonly property real dx: [7, -6, 5, -8][index]
                        readonly property real dy: [-5, 6, 8, -4][index]
                        Rectangle {
                            x: 48 + diePrint.dx; y: 48 + diePrint.dy
                            width: 160; height: 160; radius: 26
                            color: diePrint.modelData.die
                        }
                        Repeater {
                            model: diePrint.spots
                            Rectangle {
                                required property var modelData
                                x: 48 + 30 + (modelData % 3) * 50 - 14 + diePrint.dx
                                y: 48 + 30 + Math.floor(modelData / 3) * 50 - 14 + diePrint.dy
                                width: 28; height: 28; radius: 14
                                color: diePrint.modelData.pip
                            }
                        }
                        // The black screen: the die's outline and its pips.
                        Rectangle {
                            x: 48; y: 48
                            width: 160; height: 160; radius: 26
                            color: "transparent"
                            border.color: "#111111"
                            border.width: 9
                        }
                        Repeater {
                            model: diePrint.spots
                            Rectangle {
                                required property var modelData
                                x: 48 + 30 + (modelData % 3) * 50 - 12
                                y: 48 + 30 + Math.floor(modelData / 3) * 50 - 12
                                width: 24; height: 24; radius: 12
                                color: "transparent"
                                border.color: "#111111"
                                border.width: 5
                            }
                        }
                    }
                }
            }
        }
    }

    // ---- Along the front wall: the sofa, a picture and a standard lamp ----

    Node {
        position: Qt.vector3d(500, room.floorY, room.front)
        eulerRotation.y: 180
        readonly property real w: 200 * room.cm
        // Seat, back and arms, in green wool.
        Box { at: Qt.vector3d(0, 22 * room.cm, 45 * room.cm); size: Qt.vector3d(parent.w, 24 * room.cm, 70 * room.cm); color: "#4c6b55"; rough: 0.95 }
        Box { at: Qt.vector3d(0, 40 * room.cm, 14 * room.cm); size: Qt.vector3d(parent.w, 60 * room.cm, 20 * room.cm); color: "#4c6b55"; rough: 0.95 }
        Box { at: Qt.vector3d(-parent.w / 2 + 8 * room.cm, 32 * room.cm, 45 * room.cm); size: Qt.vector3d(16 * room.cm, 30 * room.cm, 70 * room.cm); color: "#45624d"; rough: 0.95 }
        Box { at: Qt.vector3d(parent.w / 2 - 8 * room.cm, 32 * room.cm, 45 * room.cm); size: Qt.vector3d(16 * room.cm, 30 * room.cm, 70 * room.cm); color: "#45624d"; rough: 0.95 }
        Box { at: Qt.vector3d(-50 * room.cm, 37 * room.cm, 30 * room.cm); size: Qt.vector3d(36 * room.cm, 30 * room.cm, 10 * room.cm); color: "#b08a3c"; rough: 0.95 }
        Repeater3D {
            model: [-1, 1]
            Box {
                required property var modelData
                at: Qt.vector3d(modelData * 90 * room.cm, 4 * room.cm, 45 * room.cm)
                size: Qt.vector3d(5 * room.cm, 8 * room.cm, 60 * room.cm)
                color: room.darkWood
            }
        }
        // The standard lamp beside it.
        Node {
            position: Qt.vector3d(130 * room.cm, 0, 30 * room.cm)
            Box { at: Qt.vector3d(0, 75 * room.cm, 0); size: Qt.vector3d(2 * room.cm, 150 * room.cm, 2 * room.cm); color: "#2a2a2a" }
            Model {
                source: "#Cylinder"
                position: Qt.vector3d(0, 1 * room.cm, 0)
                scale: Qt.vector3d(0.3 * room.cm, 0.02 * room.cm, 0.3 * room.cm)
                materials: PrincipledMaterial { baseColor: room.tone("#2a2a2a") }
            }
            Model {
                source: "#Cone"
                position: Qt.vector3d(0, 145 * room.cm, 0)
                scale: Qt.vector3d(0.5 * room.cm, 0.35 * room.cm, 0.5 * room.cm)
                materials: PrincipledMaterial {
                    lighting: PrincipledMaterial.NoLighting
                    baseColor: room.glow("#f0dca8")
                    cullMode: Material.NoCulling
                }
            }
        }
    }
    Painting {
        position: Qt.vector3d(500, room.floorY + 145 * room.cm, room.front)
        eulerRotation.y: 180
        w: 90 * room.cm
        h: 55 * room.cm
        // A harbour at dusk, as the board's own.
        picture: Component {
            Item {
                width: 480; height: 294
                Skyline {
                    anchors.fill: parent
                    blueEnd: 0.3
                    seed: 3
                }
                Rectangle {
                    y: parent.height * 0.82; width: parent.width; height: parent.height * 0.18
                    color: "#2c4a55"
                }
            }
        }
    }
}
