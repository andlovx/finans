// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// The inside of the vehicle seen from the driver's seat (BoardView's
// "driver" mode), drawn over the 3D view: the frame round the front window
// and what is in front of it. A car's windscreen, dashboard and bonnet; a
// steam engine's cab with its two front windows beside the boiler; a
// boat's bow seen from the wheelhouse; a plane's canopy and instrument
// panel. Bonnet, boiler, bow and nose are in the vehicle's colour.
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

    // Dark trim, and its lighter edge.
    readonly property color dark: "#17191d"
    readonly property color edge: "#3a3e46"
    readonly property real sx: width / 1000
    readonly property real sy: height / 1000
    // A line's width, in box units (kept even on a stretched view).
    function line(w) { return w * Math.min(sx, sy) }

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
        strokeWidth: cab.line(w)
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        PathSvg { path: cab.svg(d) }
    }

    // ---- car: windscreen pillars and roof, dashboard, bonnet, mirror,
    // steering wheel.
    Shape {
        anchors.fill: parent
        visible: cab.kind === "car"
        preferredRendererType: Shape.CurveRenderer
        // The bonnet, rounded, under the dashboard's edge.
        Fill { fillColor: cab.color; d: "M -50,1000 L -50,760 Q 500,600 1050,760 L 1050,1000 Z" }
        Line { strokeColor: Qt.lighter(cab.color, 1.35); w: 3; d: "M 120,725 Q 500,640 880,725" }
        // The dashboard.
        Fill { fillColor: cab.dark; d: "M -50,1050 L -50,800 Q 500,735 1050,800 L 1050,1050 Z" }
        Line { strokeColor: cab.edge; w: 4; d: "M -50,800 Q 500,735 1050,800" }
        // Roof and pillars.
        Fill { fillColor: cab.dark; d: "M -50,-50 L 1050,-50 L 1050,70 Q 500,105 -50,70 Z" }
        Fill { fillColor: cab.dark; d: "M -50,-50 L 60,-50 L 190,80 L 50,780 L -50,820 Z" }
        Fill { fillColor: cab.dark; d: "M 1050,-50 L 940,-50 L 810,80 L 950,780 L 1050,820 Z" }
        Line { strokeColor: cab.edge; w: 3; d: "M 190,80 L 50,780" }
        Line { strokeColor: cab.edge; w: 3; d: "M 810,80 L 950,780" }
        // The mirror.
        Fill { fillColor: cab.dark; d: "M 425,110 Q 425,100 435,100 L 565,100 Q 575,100 575,110 L 575,150 Q 575,160 565,160 L 435,160 Q 425,160 425,150 Z" }
        Line { strokeColor: cab.dark; w: 8; d: "M 500,85 L 500,102" }
        // The steering wheel, its top over the dashboard.
        Line { strokeColor: "#24272d"; w: 34; d: "M 70,1050 Q 90,820 290,815 Q 490,820 510,1050" }
    }

    // ---- train: a steam engine's cab, its two front windows beside the
    // boiler; the boiler's top, the dome and the chimney ahead.
    Shape {
        anchors.fill: parent
        visible: cab.kind === "train"
        preferredRendererType: Shape.CurveRenderer
        // The boiler, narrowing away from the cab, with dome and chimney:
        // its top seen through both windows.
        Fill { fillColor: cab.color; d: "M 180,1050 L 400,640 Q 500,600 600,640 L 820,1050 Z" }
        Line { strokeColor: Qt.lighter(cab.color, 1.35); w: 4; d: "M 400,1000 L 470,640" }
        Fill { fillColor: Qt.darker(cab.color, 1.15); d: "M 450,700 Q 450,650 500,648 Q 550,650 550,700 Z" }
        Fill { fillColor: cab.dark; d: "M 480,630 L 480,585 L 470,575 L 530,575 L 520,585 L 520,630 Q 500,638 480,630 Z" }
        // The cab's front wall, with the two windows cut out on either side
        // of a narrow post.
        Fill {
            fillColor: "#2b211b"
            d: "M -50,-50 L 1050,-50 L 1050,1050 L -50,1050 Z "
               + "M 40,140 Q 40,80 100,80 L 420,80 Q 470,80 470,130 L 470,760 L 40,760 Z "
               + "M 530,130 Q 530,80 580,80 L 900,80 Q 960,80 960,140 L 960,760 L 530,760 Z"
        }
        Line { strokeColor: "#5a4636"; w: 6; d: "M 40,140 Q 40,80 100,80 L 420,80 Q 470,80 470,130 L 470,760 L 40,760 Z" }
        Line { strokeColor: "#5a4636"; w: 6; d: "M 530,130 Q 530,80 580,80 L 900,80 Q 960,80 960,140 L 960,760 L 530,760 Z" }
        // Gauges on the backhead, below the windows.
        Line { strokeColor: "#b08a4a"; w: 6; d: "M 430,880 Q 430,840 460,840 Q 490,840 490,880 Q 490,920 460,920 Q 430,920 430,880 Z" }
        Line { strokeColor: "#b08a4a"; w: 6; d: "M 510,880 Q 510,840 540,840 Q 570,840 570,880 Q 570,920 540,920 Q 510,920 510,880 Z" }
    }

    // ---- boat: the bow seen from the wheelhouse, its deck and rails; the
    // wheelhouse window's frame.
    Shape {
        anchors.fill: parent
        visible: cab.kind === "boat"
        preferredRendererType: Shape.CurveRenderer
        // The hull's sides and the deck between them, to the stem.
        Fill { fillColor: cab.color; d: "M -50,1050 L -50,860 Q 260,700 500,590 Q 740,700 1050,860 L 1050,1050 Z" }
        Fill { fillColor: "#e9e2cf"; d: "M 30,1050 L 30,900 Q 290,730 500,625 Q 710,730 970,900 L 970,1050 Z" }
        Line { strokeColor: "#c9c0a8"; w: 2; d: "M 500,640 L 500,1050" }
        Line { strokeColor: "#c9c0a8"; w: 2; d: "M 400,690 L 330,1050" }
        Line { strokeColor: "#c9c0a8"; w: 2; d: "M 600,690 L 670,1050" }
        // The rails.
        Line { strokeColor: "#d8dade"; w: 5; d: "M -50,800 Q 260,660 500,575 Q 740,660 1050,800" }
        // The wheelhouse window: roof, sill and posts.
        Fill { fillColor: "#f2f0ea"; d: "M -50,-50 L 1050,-50 L 1050,55 Q 500,75 -50,55 Z" }
        Fill { fillColor: "#3b2a1e"; d: "M -50,1050 L -50,935 L 1050,935 L 1050,1050 Z" }
        Fill { fillColor: "#f2f0ea"; d: "M -50,-50 L 25,-50 L 25,1050 L -50,1050 Z" }
        Fill { fillColor: "#f2f0ea"; d: "M 1050,-50 L 975,-50 L 975,1050 L 1050,1050 Z" }
        Line { strokeColor: "#f2f0ea"; w: 8; d: "M 300,60 L 300,935" }
        Line { strokeColor: "#f2f0ea"; w: 8; d: "M 700,60 L 700,935" }
    }

    // ---- plane: the nose ahead, the instrument panel, the canopy's frame.
    Shape {
        anchors.fill: parent
        visible: cab.kind === "plane"
        preferredRendererType: Shape.CurveRenderer
        // The nose, over the panel.
        Fill { fillColor: cab.color; d: "M 200,820 Q 500,610 800,820 Z" }
        Line { strokeColor: Qt.lighter(cab.color, 1.35); w: 3; d: "M 330,745 Q 500,660 670,745" }
        // The instrument panel and its gauges.
        Fill { fillColor: "#1f2328"; d: "M -50,1050 L -50,790 Q 500,720 1050,790 L 1050,1050 Z" }
        Line { strokeColor: cab.edge; w: 4; d: "M -50,790 Q 500,720 1050,790" }
        Line { strokeColor: "#c8ccd2"; w: 5; d: "M 170,880 Q 170,840 210,840 Q 250,840 250,880 Q 250,920 210,920 Q 170,920 170,880 Z" }
        Line { strokeColor: "#c8ccd2"; w: 5; d: "M 320,870 Q 320,830 360,830 Q 400,830 400,870 Q 400,910 360,910 Q 320,910 320,870 Z" }
        Line { strokeColor: "#c8ccd2"; w: 5; d: "M 600,870 Q 600,830 640,830 Q 680,830 680,870 Q 680,910 640,910 Q 600,910 600,870 Z" }
        Line { strokeColor: "#c8ccd2"; w: 5; d: "M 750,880 Q 750,840 790,840 Q 830,840 830,880 Q 830,920 790,920 Q 750,920 750,880 Z" }
        // The canopy's frame: its edge, and two bows over the top.
        Line { strokeColor: "#2a2e35"; w: 30; d: "M -20,800 Q -20,-60 500,-30 Q 1020,-60 1020,800" }
        Line { strokeColor: "#2a2e35"; w: 14; d: "M 200,790 Q 250,250 390,-40" }
        Line { strokeColor: "#2a2e35"; w: 14; d: "M 800,790 Q 750,250 610,-40" }
    }
}
