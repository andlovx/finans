// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// The evening sky and the black city skyline between the inner track and
// the bank. Drawn upright (ground at the bottom); the board turns it so the
// ground faces the bank, as on the original. Buildings, towers, chimneys and
// trees are made up from a fixed seed, so the city is the same every time.
Item {
    id: city
    property int seed: 7
    // Where the sky band starts being pink, and how high the buildings reach,
    // as fractions of the height.
    property real blueEnd: 0.2
    readonly property real tallest: 0.62
    readonly property real lowest: 0.3

    // Sky: a blue band, then pink, with thin lines along the horizon.
    Rectangle {
        width: parent.width
        height: parent.height * city.blueEnd
        color: "#5d80ae"
    }
    Rectangle {
        y: parent.height * city.blueEnd
        width: parent.width
        // Stops short of the ground, so no pink shows along its edge.
        height: parent.height * (1 - city.blueEnd) - 3
        gradient: Gradient {
            GradientStop { position: 0; color: "#e9a690" }
            GradientStop { position: 1; color: "#f2c3a9" }
        }
    }
    Repeater {
        // Closer together towards the top of the sky, as on the original.
        model: [0.04, 0.09, 0.14, 0.24, 0.28, 0.33, 0.39, 0.46, 0.54, 0.63]
        Rectangle {
            required property real modelData
            y: city.height * modelData
            width: city.width
            height: Math.max(0.6, city.height * 0.008)
            color: modelData < city.blueEnd ? "#9cbbe0" : "#f8dccd"
        }
    }

    Shape {
        anchors.fill: parent
        ShapePath {
            fillColor: Theme.boardBase
            strokeColor: "transparent"
            PathSvg { path: city.svg }
        }
    }

    readonly property string svg: {
        const w = width, h = height
        if (w <= 0 || h <= 0)
            return ""
        let state = seed * 7919 + 104729
        const rnd = () => { state = (state * 9301 + 49297) % 233280; return state / 233280 }
        const f = v => (Math.round(v * 10) / 10).toString()
        let d = "M0 " + f(h)
        const to = (x, y) => { d += "L" + f(x) + " " + f(y) }
        let x = 0
        while (x < w) {
            const kind = rnd()
            const bw = Math.min(w - x, h * (0.07 + rnd() * 0.17))
            const top = h * (1 - (city.lowest + rnd() * (city.tallest - city.lowest)))
            if (kind < 0.08) {
                // A church: a tower with a spire.
                const tw = bw * 0.35
                const nave = top + h * 0.12
                to(x, nave); to(x + bw - tw, nave)
                to(x + bw - tw, top); to(x + bw - tw / 2, top - h * 0.22); to(x + bw, top)
            } else if (kind < 0.26) {
                // Trees: a row of round crowns.
                const n = 2 + Math.floor(rnd() * 3)
                const tw = bw / n
                to(x, h * 0.8)
                for (let i = 0; i < n; ++i) {
                    const r = tw / 2
                    const cy = h * (0.72 - rnd() * 0.1)
                    to(x + tw * i, cy)
                    d += "A" + f(r) + " " + f(r * 1.1) + " 0 0 1 " + f(x + tw * (i + 1)) + " " + f(cy)
                }
            } else {
                // A block: flat or gabled roof, sometimes chimneys or a mast.
                to(x, top)
                if (rnd() < 0.3) {
                    to(x + bw / 2, top - h * 0.07)
                } else if (rnd() < 0.5) {
                    const cx = x + bw * (0.2 + rnd() * 0.5)
                    to(cx, top); to(cx, top - h * 0.06); to(cx + bw * 0.08, top - h * 0.06); to(cx + bw * 0.08, top)
                } else if (rnd() < 0.3) {
                    const cx = x + bw * 0.5
                    to(cx - 0.6, top); to(cx - 0.6, top - h * 0.14); to(cx + 0.6, top - h * 0.14); to(cx + 0.6, top)
                }
                to(x + bw, top)
            }
            x += bw
        }
        to(w, h)
        d += "Z"
        return d
    }
}
