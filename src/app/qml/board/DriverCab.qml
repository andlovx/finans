// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// The inside of the vehicle seen from the driver's seat (BoardView's
// "driver" mode), drawn over the 3D view: the frame round the front window
// and what is in front of it. A car's windscreen, dashboard, bonnet and
// steering wheel; a steam engine's cab with its two front windows beside
// the boiler, the firebox door and the regulator; a boat's bow seen from
// the wheelhouse, its wheel and compass; a plane's canopy, nose, panel and
// stick. Bonnet, boiler, hull and nose are in the vehicle's colour. Round
// the seat, for looking round: the sides, the back, roof and floor (a car's
// doors and back seat, the engine's cab walls and its tender, the
// wheelhouse's walls and door, the cockpit's sides and the wing).
//
// It goes with the driving: the wheels and the stick turn as the track
// turns (`steer`), the dials rise while driving (`drive`), the compasses
// turn with the vehicle (`heading`), the plane's horizon shows its bank.
//
// Drawn in units of a 1000 by 1000 box stretched over the view. It moves
// with the vehicle when the driver looks round (`lookYaw`, `lookPitch`,
// degrees; `pixelsPerDegree` of the view).
Item {
    id: cab
    property string kind: "car"
    property color color: "#1c3394"
    property real lookYaw: 0
    property real lookPitch: 0
    property real pixelsPerDegree: 10
    // Steering, degrees, right positive; 0 standing to 1 driving; the way
    // the vehicle faces on the board (degrees, 0 right, 90 down); a plane's
    // bank, degrees, right wing down positive.
    property real steer: 0
    property real drive: 0
    property real heading: 0
    property real bank: 0

    readonly property color dark: "#17191d"
    readonly property color paintLight: Qt.lighter(color, 1.3)
    readonly property color paintDark: Qt.darker(color, 1.6)
    readonly property real sx: width / 1000
    readonly property real sy: height / 1000
    // Box units to pixels: across, down, and for round things and lines
    // (kept round on a stretched view).
    function bx(v) { return v * sx }
    function by(v) { return v * sy }
    function u(v) { return v * Math.min(sx, sy) }

    // A path in box units, as SVG ("M x,y L x,y Q cx,cy x,y Z"), in pixels.
    function svg(d) {
        return d.replace(/(-?[\d.]+),(-?[\d.]+)/g,
                         (m, x, y) => (Number(x) * sx).toFixed(1) + "," + (Number(y) * sy).toFixed(1))
    }

    // Fixed to the vehicle: when the driver looks right, it moves left.
    transform: Translate {
        x: -cab.lookYaw * cab.pixelsPerDegree
        y: -cab.lookPitch * cab.pixelsPerDegree
    }

    component Fill: ShapePath {
        property string d
        strokeWidth: -1
        fillRule: ShapePath.OddEvenFill
        PathSvg { path: cab.svg(d) }
    }
    component Line: ShapePath {
        property string d
        property real w: 4
        fillColor: "transparent"
        strokeWidth: cab.u(w)
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        PathSvg { path: cab.svg(d) }
    }
    // A gradient down the view, between box heights y1b and y2b.
    component Down: LinearGradient {
        property real y1b: 0
        property real y2b: 1000
        x1: 0; x2: 0
        y1: cab.by(y1b); y2: cab.by(y2b)
    }
    // A gradient across the view, between box widths x1b and x2b.
    component Across: LinearGradient {
        property real x1b: 0
        property real x2b: 1000
        y1: 0; y2: 0
        x1: cab.bx(x1b); x2: cab.bx(x2b)
    }

    // Something round, centred on box point (cx, cy), `r` box units in
    // radius, turned by `angle` degrees.
    component Round: Item {
        property real cx: 0
        property real cy: 0
        property real r: 50
        property real angle: 0
        x: cab.bx(cx) - width / 2
        y: cab.by(cy) - height / 2
        width: cab.u(2 * r)
        height: width
        rotation: angle
    }

    // A dial: a face, ticks, and a needle at `value` (0 to 1) across 240
    // degrees from bottom left.
    component Dial: Round {
        id: dial
        property real value: 0
        property color face: "#0f1114"
        property color mark: "#d8dce2"
        property color rim: "#6b7078"
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: dial.face
            border.color: dial.rim
            border.width: Math.max(1, width * 0.06)
        }
        Repeater {
            model: 9
            Rectangle {
                required property int index
                x: dial.width / 2 - width / 2
                y: dial.width * 0.1
                width: Math.max(1, dial.width * 0.03)
                height: dial.width * 0.1
                color: dial.mark
                transform: Rotation {
                    origin.x: Math.max(1, dial.width * 0.03) / 2
                    origin.y: dial.width * 0.4
                    angle: -120 + index * 30
                }
            }
        }
        Rectangle {
            x: dial.width / 2 - width / 2
            y: dial.width * 0.14
            width: Math.max(1.5, dial.width * 0.045)
            height: dial.width * 0.38
            radius: width / 2
            color: "#ff7a2f"
            transform: Rotation {
                origin.x: Math.max(1.5, dial.width * 0.045) / 2
                origin.y: dial.width * 0.36
                angle: -120 + 240 * Math.max(0, Math.min(1, dial.value))
            }
        }
        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.14
            height: width
            radius: width / 2
            color: dial.rim
        }
    }

    // A faint reflection on the glass.
    component Glare: Rectangle {
        rotation: -24
        opacity: 0.07
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 0.5; color: "white" }
            GradientStop { position: 1; color: "transparent" }
        }
    }

    // ---- round the driver: the vehicle's sides, its back, roof and floor,
    // for looking round (lookYaw, lookPitch). Laid out in degrees round the
    // seat: `az` to the right of straight ahead, `el` up from the middle of
    // the view, where the front picture (the 1000 by 1000 box) spans
    // `half` degrees either side and 27.5 up and down. Each side is drawn
    // from the front picture's edge to half past straight behind, the left
    // as the right mirrored, so that the back is whole whichever way the
    // head has turned. Under the front picture, which covers its middle.
    Item {
        id: around
        anchors.fill: parent
        readonly property real ppd: cab.pixelsPerDegree
        readonly property real half: width / 2 / ppd
        // Straight behind, and as far as a side is drawn.
        readonly property real end: 180 + half
        function ax(az) { return width / 2 + az * ppd }
        function ay(el) { return height / 2 - el * ppd }
        // The colour at el of [el, colour] stops from the top down.
        function shadeAt(stops, el) {
            if (stops.length === 0)
                return "transparent"
            if (el >= stops[0][0])
                return stops[0][1]
            for (let i = 1; i < stops.length; ++i) {
                if (el >= stops[i][0]) {
                    const t = (stops[i - 1][0] - el) / (stops[i - 1][0] - stops[i][0])
                    const c0 = Qt.color(stops[i - 1][1]), c1 = Qt.color(stops[i][1])
                    return Qt.rgba(c0.r + (c1.r - c0.r) * t, c0.g + (c1.g - c0.g) * t, c0.b + (c1.b - c0.b) * t, 1)
                }
            }
            return stops[stops.length - 1][1]
        }

        // The train cab's wall, shaded down as its front is (el, colour).
        readonly property var trainWall: [[30.25, "#3a2c22"], [-6, "#2b211b"], [-30.25, "#1a1410"]]
        readonly property color brass: "#9a7a4a"
        readonly property color boatWhite: "#ecebe5"
        readonly property color boatWood: "#4a3322"
        // What is round the seat: across the whole way round (`all`), and on
        // the right side (`side`, mirrored to the left): spans from az a to
        // b and el lo to hi; `frame` draws only an outline, `round` rounds
        // the corners, `shade` colours it down by el ([el, colour] from the
        // top) instead. `shapes` are polygons of [az, el] points, mirrored.
        readonly property var parts: {
            const H = half - 2, E = end
            switch (cab.kind) {
            case "car": return {
                all: [{ a: -E, b: E, lo: 21, hi: 95, color: "#3a3e46" },        // roof lining
                      { a: -E, b: E, lo: -95, hi: -29, color: "#141619" }],     // floor
                side: [{ a: H, b: 150, lo: -95, hi: -16, color: "#26292f" },    // the doors
                       { a: H, b: 150, lo: -17, hi: -15.5, color: "#4a4f58" },  // window sill
                       { a: H, b: 150, lo: -25, hi: -23.5, color: "#3a3e46" },  // armrests
                       { a: 117.5, b: 118.5, lo: -95, hi: -16, color: "#17191d" }, // between the doors
                       { a: 74, b: 84, lo: -20.5, hi: -18.5, color: "#50555f", round: true }, // handles
                       { a: 134, b: 144, lo: -20.5, hi: -18.5, color: "#50555f", round: true },
                       { a: H, b: H + 3, lo: -16, hi: 22, color: "#1b1e23" },   // windscreen pillar
                       { a: 108, b: 118, lo: -16, hi: 22, color: "#1b1e23" },   // middle pillar
                       { a: 150, b: 168, lo: -16, hi: 22, color: "#1b1e23" },   // back pillar
                       { a: 150, b: E, lo: -95, hi: -11, color: "#2f3239" },    // back seat
                       { a: 168, b: E, lo: -12, hi: -11, color: "#40444d" },
                       { a: 166, b: 177, lo: -11, hi: -3, color: "#2f3239", round: true }, // headrests
                       { a: 168, b: E, lo: 17, hi: 22, color: "#2a2d33" }],     // over the back window
                shapes: [{ color: cab.color, points: [[H + 4, -14], [H + 13, -13], [H + 13, -7], [H + 5, -8]] }] // outside mirror
            }
            case "train": return {
                all: [{ a: -E, b: E, lo: 23, hi: 95, color: "#241b16" },        // cab roof
                      { a: -E, b: E, lo: -95, hi: -29, color: "#3b2d22" }],     // footplate
                side: [{ a: H, b: 150, lo: -95, hi: -10, shade: around.trainWall }, // the cab's sides,
                       { a: H, b: 150, lo: 16, hi: 23, shade: around.trainWall },  // round a window
                       { a: H, b: 72, lo: -10, hi: 16, shade: around.trainWall },
                       { a: 112, b: 150, lo: -10, hi: 16, shade: around.trainWall },
                       { a: 72, b: 112, lo: -10, hi: 16, frame: around.brass, round: true },
                       { a: H, b: 150, lo: -31, hi: -29.5, color: "#5c4a33" },
                       { a: 150, b: 157, lo: -95, hi: 23, color: "#1c1612" },  // the open back's edge
                       { a: 157, b: E, lo: -95, hi: -14, color: cab.paintDark }, // the tender,
                       { a: 157, b: E, lo: -14, hi: -10, color: cab.color },
                       { a: 157, b: E, lo: -10, hi: -6, color: "#151210" }],   // heaped with coal
                shapes: [{ color: "#151210", points: [[157, -7], [166, -3], [175, -1.5], [185, -1.5], [194, -3], [203, -7]] }]
            }
            case "boat": return {
                all: [{ a: -E, b: E, lo: 24, hi: 95, color: "#d9d6ce" },        // wheelhouse roof
                      { a: -E, b: E, lo: -95, hi: -29, color: "#5a3d26" }],     // deck boards
                side: [{ a: H, b: 160, lo: -95, hi: -24, color: around.boatWood }, // wooden sides
                       { a: H, b: 160, lo: -25, hi: -23, color: "#6a4a30" },    // the sill
                       { a: H, b: 160, lo: -40, hi: -39.5, color: "#3a281a" },  // planks
                       { a: H, b: 160, lo: -55, hi: -54.5, color: "#3a281a" },
                       { a: H, b: H + 4, lo: -23, hi: 24, color: around.boatWhite }, // window posts
                       { a: 80, b: 84, lo: -23, hi: 24, color: around.boatWhite },
                       { a: 122, b: 126, lo: -23, hi: 24, color: around.boatWhite },
                       { a: 160, b: E, lo: -95, hi: 24, color: around.boatWhite }, // the back wall,
                       { a: 171, b: 189, lo: -60, hi: 14, color: "#6a4a30", round: true }, // its door
                       { a: 174, b: 186, lo: -2, hi: 10, color: "#2b2f36", round: true },  // and its window
                       { a: 186.5, b: 188, lo: -24, hi: -21, color: around.brass, round: true }]
            }
            case "plane": return {
                all: [{ a: -E, b: E, lo: -95, hi: -29, color: "#1e2125" }],     // cockpit floor
                side: [{ a: H, b: E, lo: -95, hi: -15, color: "#2c3036" },      // cockpit sides, level
                       { a: H, b: E, lo: -16, hi: -14, color: cab.paintLight }, // with the panel; the canopy rail
                       { a: 98, b: 100, lo: -14, hi: 70, color: "#3a3f47" },    // canopy bows
                       { a: 150, b: 152, lo: -14, hi: 70, color: "#3a3f47" },
                       { a: 168, b: E, lo: -95, hi: -14, color: cab.paintDark }, // behind the seat
                       { a: 170, b: 184, lo: -30, hi: 4, color: "#1b1d21", round: true }], // headrest
                shapes: [{ color: cab.color, points: [[58, -14], [122, -14], [101, -3], [89, -3]] }] // the wing
            }
            default: return { all: [], side: [] }
            }
        }

        component Span: Rectangle {
            property var part
            property real sign: 1
            readonly property real a: sign > 0 ? part.a : -part.b
            readonly property real b: sign > 0 ? part.b : -part.a
            x: around.ax(a)
            y: around.ay(part.hi)
            width: (b - a) * around.ppd
            height: (part.hi - part.lo) * around.ppd
            radius: part.round ? Math.min(width, height) * 0.2 : 0
            // Its colour, or shaded down: the colours at its top and bottom
            // edge. (A Gradient given by id from among its children is not
            // drawn; one set here is.)
            readonly property color topColor: part.frame ? "transparent" : part.shade ? around.shadeAt(part.shade, part.hi) : part.color
            readonly property color bottomColor: part.frame ? "transparent" : part.shade ? around.shadeAt(part.shade, part.lo) : part.color
            color: topColor
            gradient: Gradient {
                GradientStop { position: 0; color: topColor }
                GradientStop { position: 1; color: bottomColor }
            }
            border.width: part.frame ? Math.max(2, around.ppd * 0.8) : 0
            border.color: part.frame || "transparent"
        }
        Repeater {
            model: around.parts.all
            Span { required property var modelData; part: modelData }
        }
        Repeater {
            model: [1, -1]
            Item {
                id: sideItem
                required property real modelData
                anchors.fill: parent
                Repeater {
                    model: around.parts.side
                    Span { required property var modelData; part: modelData; sign: sideItem.modelData }
                }
                Repeater {
                    model: around.parts.shapes || []
                    Shape {
                        required property var modelData
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeWidth: -1
                            fillColor: modelData.color
                            PathPolyline {
                                path: modelData.points.map(p => Qt.point(around.ax(sideItem.modelData * p[0]), around.ay(p[1])))
                            }
                        }
                    }
                }
            }
        }
    }

    // ---- car: bonnet, dashboard with its dials, windscreen pillars and
    // roof, sun visors, mirror; the steering wheel.
    Item {
        anchors.fill: parent
        visible: cab.kind === "car"

        Glare { x: cab.bx(200); y: cab.by(-100); width: cab.bx(160); height: cab.by(900) }
        Glare { x: cab.bx(330); y: cab.by(-100); width: cab.bx(60); height: cab.by(900) }

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            // The bonnet, lit from above, its crease down the middle.
            Fill {
                d: "M -50,1000 L -50,760 Q 500,600 1050,760 L 1050,1000 Z"
                fillGradient: Down {
                    y1b: 640; y2b: 820
                    GradientStop { position: 0; color: cab.paintLight }
                    GradientStop { position: 0.55; color: cab.color }
                    GradientStop { position: 1; color: cab.paintDark }
                }
            }
            Line { strokeColor: Qt.lighter(cab.color, 1.6); w: 3; d: "M 120,725 Q 500,642 880,725" }
            Line { strokeColor: cab.paintDark; w: 2; d: "M 500,655 L 500,800" }
            // The dashboard.
            Fill {
                d: "M -50,1050 L -50,800 Q 500,735 1050,800 L 1050,1050 Z"
                fillGradient: Down {
                    y1b: 760; y2b: 1000
                    GradientStop { position: 0; color: "#2c3037" }
                    GradientStop { position: 0.25; color: "#1b1e23" }
                    GradientStop { position: 1; color: "#0f1114" }
                }
            }
            Line { strokeColor: "#4a4f58"; w: 4; d: "M -50,800 Q 500,735 1050,800" }
            // The hood over the dials.
            Fill { fillColor: "#23262c"; d: "M 120,840 Q 130,770 290,765 Q 450,770 460,840 Z" }
            // Roof lining and pillars.
            Fill {
                d: "M -50,-50 L 1050,-50 L 1050,70 Q 500,105 -50,70 Z"
                fillGradient: Down {
                    y1b: -50; y2b: 100
                    GradientStop { position: 0; color: "#4a4e57" }
                    GradientStop { position: 1; color: "#2a2d33" }
                }
            }
            Fill {
                d: "M -50,-50 L 60,-50 L 190,80 L 50,780 L -50,820 Z"
                fillGradient: Across {
                    x1b: -50; x2b: 190
                    GradientStop { position: 0; color: "#0e1013" }
                    GradientStop { position: 1; color: "#2a2d33" }
                }
            }
            Fill {
                d: "M 1050,-50 L 940,-50 L 810,80 L 950,780 L 1050,820 Z"
                fillGradient: Across {
                    x1b: 1050; x2b: 810
                    GradientStop { position: 0; color: "#0e1013" }
                    GradientStop { position: 1; color: "#2a2d33" }
                }
            }
            Line { strokeColor: "#50555f"; w: 3; d: "M 190,80 L 50,780" }
            Line { strokeColor: "#50555f"; w: 3; d: "M 810,80 L 950,780" }
            // Sun visors, folded up.
            Fill { fillColor: "#3c4048"; d: "M 160,75 Q 160,60 175,60 L 395,60 Q 410,60 410,75 L 410,110 Q 410,122 395,122 L 175,122 Q 160,122 160,110 Z" }
            Fill { fillColor: "#3c4048"; d: "M 590,75 Q 590,60 605,60 L 825,60 Q 840,60 840,75 L 840,110 Q 840,122 825,122 L 605,122 Q 590,122 590,110 Z" }
            // The mirror, showing the dim room behind.
            Line { strokeColor: "#24272d"; w: 8; d: "M 500,90 L 500,110" }
            Fill { fillColor: "#24272d"; d: "M 420,118 Q 420,106 432,106 L 568,106 Q 580,106 580,118 L 580,162 Q 580,174 568,174 L 432,174 Q 420,174 420,162 Z" }
            Fill {
                d: "M 430,122 Q 430,114 438,114 L 562,114 Q 570,114 570,122 L 570,158 Q 570,166 562,166 L 438,166 Q 430,166 430,158 Z"
                fillGradient: Down {
                    y1b: 114; y2b: 166
                    GradientStop { position: 0; color: "#4a4038" }
                    GradientStop { position: 1; color: "#211b17" }
                }
            }
        }
        // The dials: speed and revs.
        Dial { cx: 225; cy: 830; r: 52; value: 0.05 + 0.55 * cab.drive }
        Dial { cx: 355; cy: 830; r: 52; value: 0.12 + 0.4 * cab.drive }
        // The steering wheel: rim, three spokes, hub.
        Round {
            id: wheel
            cx: 290; cy: 990; r: 250
            angle: Math.max(-110, Math.min(110, cab.steer * 2.5))
            Repeater {
                model: [0, 90, 180]
                Rectangle {
                    required property real modelData
                    x: wheel.width / 2
                    y: wheel.height / 2 - height / 2
                    width: wheel.width * 0.46
                    height: wheel.width * 0.06
                    color: "#26292f"
                    transformOrigin: Item.Left
                    rotation: modelData
                }
            }
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: "transparent"
                border.width: parent.width * 0.075
                border.color: "#202328"
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: parent.border.width * 0.25
                    radius: width / 2
                    color: "transparent"
                    border.width: 1.5
                    border.color: "#3a3e46"
                }
            }
            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.22
                height: width
                radius: width / 2
                color: "#2b2f36"
                border.color: "#454a53"
                border.width: 2
            }
        }
    }

    // ---- train: a steam engine's cab, its two front windows beside the
    // boiler; the firebox door, gauges and the regulator below.
    Item {
        anchors.fill: parent
        visible: cab.kind === "train"

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            // The boiler, round, lit along its top; its bands, the dome and
            // the chimney.
            Fill {
                d: "M 180,1050 L 400,640 Q 500,600 600,640 L 820,1050 Z"
                fillGradient: Across {
                    x1b: 300; x2b: 700
                    GradientStop { position: 0; color: cab.paintDark }
                    GradientStop { position: 0.45; color: cab.paintLight }
                    GradientStop { position: 0.6; color: cab.color }
                    GradientStop { position: 1; color: cab.paintDark }
                }
            }
            Line { strokeColor: "#c9a45a"; w: 5; d: "M 352,730 Q 500,700 648,730" }
            Line { strokeColor: "#c9a45a"; w: 6; d: "M 290,870 Q 500,830 710,870" }
            Fill {
                d: "M 450,700 Q 450,650 500,648 Q 550,650 550,700 Z"
                fillGradient: Across {
                    x1b: 450; x2b: 550
                    GradientStop { position: 0; color: cab.paintDark }
                    GradientStop { position: 0.4; color: cab.paintLight }
                    GradientStop { position: 1; color: cab.paintDark }
                }
            }
            Fill { fillColor: cab.dark; d: "M 480,630 L 480,585 L 470,575 L 530,575 L 520,585 L 520,630 Q 500,638 480,630 Z" }
        }
        Glare { x: cab.bx(120); y: cab.by(60); width: cab.bx(110); height: cab.by(720) }
        Glare { x: cab.bx(620); y: cab.by(60); width: cab.bx(110); height: cab.by(720) }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            // The cab's front wall, with the two windows cut out on either
            // side of a narrow post; brass frames round them.
            Fill {
                d: "M -50,-50 L 1050,-50 L 1050,1050 L -50,1050 Z "
                   + "M 40,140 Q 40,80 100,80 L 420,80 Q 470,80 470,130 L 470,760 L 40,760 Z "
                   + "M 530,130 Q 530,80 580,80 L 900,80 Q 960,80 960,140 L 960,760 L 530,760 Z"
                fillGradient: Down {
                    y1b: -50; y2b: 1050
                    GradientStop { position: 0; color: "#3a2c22" }
                    GradientStop { position: 0.6; color: "#2b211b" }
                    GradientStop { position: 1; color: "#1a1410" }
                }
            }
            Line { strokeColor: "#9a7a4a"; w: 7; d: "M 40,140 Q 40,80 100,80 L 420,80 Q 470,80 470,130 L 470,760 L 40,760 Z" }
            Line { strokeColor: "#9a7a4a"; w: 7; d: "M 530,130 Q 530,80 580,80 L 900,80 Q 960,80 960,140 L 960,760 L 530,760 Z" }
            Line { strokeColor: "#5c4a33"; w: 3; d: "M 25,140 Q 25,65 100,65 L 420,65 Q 485,65 485,130 L 485,775 L 25,775 Z" }
            Line { strokeColor: "#5c4a33"; w: 3; d: "M 515,130 Q 515,65 580,65 L 900,65 Q 975,65 975,140 L 975,775 L 515,775 Z" }
        }
        // Rivets round the windows.
        Repeater {
            model: [[12, 300], [12, 450], [12, 600], [500, 300], [500, 450], [500, 600], [988, 300], [988, 450], [988, 600],
                    [180, 40], [330, 40], [670, 40], [820, 40], [180, 800], [330, 800], [670, 800], [820, 800]]
            Round {
                required property var modelData
                cx: modelData[0]; cy: modelData[1]; r: 7
                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    gradient: Gradient {
                        GradientStop { position: 0; color: "#7a6550" }
                        GradientStop { position: 1; color: "#2a2018" }
                    }
                }
            }
        }
        // The firebox door, the fire flickering round its edges.
        Item {
            x: cab.bx(400); y: cab.by(880); width: cab.bx(200); height: cab.by(170)
            Rectangle {
                anchors.fill: parent
                anchors.margins: -cab.u(8)
                radius: cab.u(14)
                color: "#ff8a2a"
                opacity: 0.55
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    running: cab.visible && cab.kind === "train"
                    NumberAnimation { to: 0.8; duration: 230; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 0.45; duration: 310; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 0.7; duration: 170; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 0.5; duration: 270; easing.type: Easing.InOutSine }
                }
            }
            Rectangle {
                anchors.fill: parent
                radius: cab.u(10)
                gradient: Gradient {
                    GradientStop { position: 0; color: "#3b3f45" }
                    GradientStop { position: 1; color: "#1c1e22" }
                }
                border.color: "#5a5f68"
                border.width: 2
            }
            Rectangle {
                x: parent.width * 0.4; y: parent.height * 0.35
                width: parent.width * 0.2; height: cab.u(10)
                radius: height / 2
                color: "#8a8f98"
            }
        }
        // Gauges: the steam pressure rises while driving; the water.
        Dial { cx: 330; cy: 860; r: 48; face: "#efe6cf"; mark: "#2a2420"; rim: "#b08a4a"; value: 0.45 + 0.3 * cab.drive }
        Dial { cx: 670; cy: 860; r: 48; face: "#efe6cf"; mark: "#2a2420"; rim: "#b08a4a"; value: 0.6 }
        // The regulator, pulled open while driving.
        Round {
            id: regulator
            cx: 800; cy: 950; r: 130
            angle: -55 + 45 * cab.drive
            Rectangle {
                x: regulator.width / 2 - width / 2
                y: 0
                width: cab.u(14)
                height: regulator.height / 2
                radius: width / 2
                color: "#b08a4a"
            }
            Rectangle {
                anchors.centerIn: parent
                width: cab.u(36); height: width; radius: width / 2
                color: "#6b5434"
            }
        }
    }

    // ---- boat: the bow seen from the wheelhouse, its deck and rails; the
    // wheelhouse window's frame; the compass and the wheel.
    Item {
        anchors.fill: parent
        visible: cab.kind === "boat"

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            // The hull's sides, and the deck between them out to the stem.
            Fill {
                d: "M -50,1050 L -50,860 Q 260,700 500,590 Q 740,700 1050,860 L 1050,1050 Z"
                fillGradient: Down {
                    y1b: 590; y2b: 1000
                    GradientStop { position: 0; color: cab.paintLight }
                    GradientStop { position: 1; color: cab.paintDark }
                }
            }
            Fill {
                d: "M 30,1050 L 30,900 Q 290,730 500,625 Q 710,730 970,900 L 970,1050 Z"
                fillGradient: Down {
                    y1b: 625; y2b: 1000
                    GradientStop { position: 0; color: "#cdbf9c" }
                    GradientStop { position: 1; color: "#efe6cf" }
                }
            }
            // The planks, running to the stem.
            Line { strokeColor: "#b9ab88"; w: 2; d: "M 500,640 L 500,1050" }
            Line { strokeColor: "#b9ab88"; w: 2; d: "M 440,670 L 400,1050" }
            Line { strokeColor: "#b9ab88"; w: 2; d: "M 560,670 L 600,1050" }
            Line { strokeColor: "#b9ab88"; w: 2; d: "M 375,705 L 280,1050" }
            Line { strokeColor: "#b9ab88"; w: 2; d: "M 625,705 L 720,1050" }
            Line { strokeColor: "#b9ab88"; w: 2; d: "M 300,750 L 150,1050" }
            Line { strokeColor: "#b9ab88"; w: 2; d: "M 700,750 L 850,1050" }
            // A hatch on the foredeck.
            Fill { fillColor: "#8a7656"; d: "M 445,720 L 555,720 L 575,790 L 425,790 Z" }
            Line { strokeColor: "#5e4f39"; w: 3; d: "M 445,720 L 555,720 L 575,790 L 425,790 Z" }
            // The rails and their posts.
            Line { strokeColor: "#e4e6ea"; w: 5; d: "M -50,800 Q 260,660 500,575 Q 740,660 1050,800" }
            Line { strokeColor: "#c8ccd2"; w: 3; d: "M 120,722 L 135,790" }
            Line { strokeColor: "#c8ccd2"; w: 3; d: "M 280,655 L 290,720" }
            Line { strokeColor: "#c8ccd2"; w: 3; d: "M 410,606 L 414,655" }
            Line { strokeColor: "#c8ccd2"; w: 3; d: "M 880,722 L 865,790" }
            Line { strokeColor: "#c8ccd2"; w: 3; d: "M 720,655 L 710,720" }
            Line { strokeColor: "#c8ccd2"; w: 3; d: "M 590,606 L 586,655" }
        }
        Glare { x: cab.bx(160); y: cab.by(40); width: cab.bx(120); height: cab.by(800) }
        Glare { x: cab.bx(760); y: cab.by(40); width: cab.bx(60); height: cab.by(800) }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            // The wheelhouse window: roof, wooden sill and posts.
            Fill {
                d: "M -50,-50 L 1050,-50 L 1050,55 Q 500,75 -50,55 Z"
                fillGradient: Down {
                    y1b: -50; y2b: 70
                    GradientStop { position: 0; color: "#ffffff" }
                    GradientStop { position: 1; color: "#d9d6ce" }
                }
            }
            Fill {
                d: "M -50,1050 L -50,935 L 1050,935 L 1050,1050 Z"
                fillGradient: Down {
                    y1b: 935; y2b: 1050
                    GradientStop { position: 0; color: "#6a4a30" }
                    GradientStop { position: 0.15; color: "#4a3322" }
                    GradientStop { position: 1; color: "#2c1e14" }
                }
            }
            Fill { fillColor: "#ecebe5"; d: "M -50,-50 L 25,-50 L 25,1050 L -50,1050 Z" }
            Fill { fillColor: "#ecebe5"; d: "M 1050,-50 L 975,-50 L 975,1050 L 1050,1050 Z" }
            Line { strokeColor: "#ecebe5"; w: 8; d: "M 300,60 L 300,935" }
            Line { strokeColor: "#ecebe5"; w: 8; d: "M 700,60 L 700,935" }
        }
        // The compass in its binnacle, its card turning against the boat:
        // north is up the board (heading -90).
        Round {
            cx: 200; cy: 960; r: 62
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: "#b08a4a"
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: parent.width * 0.1
                radius: width / 2
                color: "#efe6cf"
                rotation: -(cab.heading + 90)
                Rectangle {
                    x: parent.width / 2 - width / 2
                    y: parent.height * 0.08
                    width: parent.width * 0.16
                    height: parent.height * 0.42
                    color: "#c43a2f"
                }
                Rectangle {
                    x: parent.width / 2 - width / 2
                    y: parent.height * 0.5
                    width: parent.width * 0.16
                    height: parent.height * 0.42
                    color: "#2a2420"
                }
            }
            Rectangle {
                x: parent.width / 2 - width / 2
                y: 0
                width: 2
                height: parent.height * 0.2
                color: "#2a2420"
            }
        }
        // The wheel: wooden, eight spokes with handles.
        Round {
            id: helm
            cx: 500; cy: 1030; r: 200
            angle: cab.steer * 4
            Repeater {
                model: 8
                Item {
                    required property int index
                    anchors.fill: parent
                    rotation: index * 45
                    Rectangle {
                        x: helm.width / 2 - width / 2
                        y: -helm.height * 0.08
                        width: helm.width * 0.04
                        height: helm.height * 0.58
                        radius: width / 2
                        color: "#7a5532"
                    }
                    Rectangle {
                        x: helm.width / 2 - width / 2
                        y: -helm.height * 0.14
                        width: helm.width * 0.06
                        height: helm.height * 0.12
                        radius: width / 2
                        color: "#a5784a"
                    }
                }
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: parent.width * 0.06
                radius: width / 2
                color: "transparent"
                border.width: helm.width * 0.06
                border.color: "#8a6038"
            }
            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.2; height: width; radius: width / 2
                color: "#6a4628"
                border.color: "#b08a4a"
                border.width: 3
            }
        }
    }

    // ---- plane: the nose ahead, the panel's instruments, the stick, and
    // the canopy's frame.
    Item {
        anchors.fill: parent
        visible: cab.kind === "plane"

        Glare { x: cab.bx(220); y: cab.by(-60); width: cab.bx(140); height: cab.by(800) }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            // The nose over the panel, lit along its top.
            Fill {
                d: "M 200,820 Q 500,610 800,820 Z"
                fillGradient: Down {
                    y1b: 700; y2b: 820
                    GradientStop { position: 0; color: cab.paintLight }
                    GradientStop { position: 1; color: cab.paintDark }
                }
            }
            Line { strokeColor: Qt.lighter(cab.color, 1.6); w: 3; d: "M 330,745 Q 500,660 670,745" }
            // The panel, and the glare shield over it.
            Fill {
                d: "M -50,1050 L -50,790 Q 500,720 1050,790 L 1050,1050 Z"
                fillGradient: Down {
                    y1b: 740; y2b: 1050
                    GradientStop { position: 0; color: "#2b3036" }
                    GradientStop { position: 1; color: "#15181c" }
                }
            }
            Fill { fillColor: "#0f1114"; d: "M -50,800 Q 500,728 1050,800 L 1050,770 Q 500,700 -50,770 Z" }
            Line { strokeColor: "#4a4f58"; w: 3; d: "M -50,770 Q 500,700 1050,770" }
        }
        // Speed, the artificial horizon, height, and the compass.
        Dial { cx: 190; cy: 880; r: 58; value: 0.1 + 0.6 * cab.drive }
        Round {
            id: horizon
            cx: 360; cy: 870; r: 58
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: "#0f1114"
                border.color: "#6b7078"
                border.width: Math.max(1, width * 0.06)
            }
            // Sky and ground, leaning against the bank.
            Rectangle {
                anchors.fill: parent
                anchors.margins: horizon.width * 0.2
                radius: width * 0.1
                clip: true
                color: "transparent"
                Item {
                    anchors.centerIn: parent
                    width: parent.width * 1.6
                    height: width
                    rotation: -cab.bank
                    Rectangle { width: parent.width; height: parent.height / 2; color: "#3d7cc9" }
                    Rectangle { y: parent.height / 2; width: parent.width; height: parent.height / 2; color: "#7a5432" }
                    Rectangle { y: parent.height / 2 - 1; width: parent.width; height: 2; color: "white" }
                }
            }
            // The little plane.
            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.5
                height: Math.max(2, parent.width * 0.05)
                color: "#ffb020"
            }
        }
        Dial { cx: 640; cy: 870; r: 58; value: 0.62 }
        Round {
            id: compass
            cx: 810; cy: 880; r: 58
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: "#0f1114"
                border.color: "#6b7078"
                border.width: Math.max(1, width * 0.06)
            }
            Item {
                anchors.fill: parent
                rotation: -(cab.heading + 90)
                Repeater {
                    model: 12
                    Rectangle {
                        required property int index
                        x: compass.width / 2 - width / 2
                        y: compass.width * 0.1
                        width: Math.max(1, compass.width * 0.03)
                        height: compass.width * (index % 3 === 0 ? 0.14 : 0.08)
                        color: index === 0 ? "#ff7a2f" : "#d8dce2"
                        transform: Rotation {
                            origin.x: Math.max(1, compass.width * 0.03) / 2
                            origin.y: compass.width * 0.4
                            angle: index * 30
                        }
                    }
                }
            }
            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.08; height: parent.width * 0.4
                color: "#ffb020"
            }
        }
        // The stick, leaning with the turn.
        Round {
            id: stick
            cx: 500; cy: 1060; r: 200
            angle: Math.max(-25, Math.min(25, cab.steer * 0.8))
            Rectangle {
                x: stick.width / 2 - width / 2
                y: 0
                width: cab.u(32)
                height: stick.height / 2
                radius: width / 2
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "#1a1c20" }
                    GradientStop { position: 0.5; color: "#3a3e46" }
                    GradientStop { position: 1; color: "#1a1c20" }
                }
            }
            Rectangle {
                x: stick.width / 2 - width / 2
                y: -cab.u(30)
                width: cab.u(64)
                height: cab.u(100)
                radius: cab.u(18)
                color: "#24272d"
                border.color: "#454a53"
                border.width: 2
            }
        }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            // The canopy's frame: its edge, and two bows over the top, each
            // with a lit edge.
            Line { strokeColor: "#2a2e35"; w: 30; d: "M -20,800 Q -20,-60 500,-30 Q 1020,-60 1020,800" }
            Line { strokeColor: "#4a505a"; w: 4; d: "M 2,800 Q 2,-38 500,-8 Q 998,-38 998,800" }
            Line { strokeColor: "#2a2e35"; w: 14; d: "M 200,790 Q 250,250 390,-40" }
            Line { strokeColor: "#4a505a"; w: 3; d: "M 208,790 Q 258,250 398,-40" }
            Line { strokeColor: "#2a2e35"; w: 14; d: "M 800,790 Q 750,250 610,-40" }
            Line { strokeColor: "#4a505a"; w: 3; d: "M 792,790 Q 742,250 602,-40" }
        }
    }
}
