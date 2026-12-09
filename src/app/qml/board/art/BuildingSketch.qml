// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import Finans

// The line drawing of the buildings printed on a plot of the original board:
// houses with gables, shops with big windows and awnings, factories with
// saw-tooth roofs and chimneys. Made up from the square number, so every plot
// gets its own street but the same one every time.
Shape {
    id: sketch
    property string kind: "residential" // residential, commercial or industrial
    property int seed: 1

    ShapePath {
        strokeColor: Theme.ink
        strokeWidth: Math.max(0.6, Math.min(sketch.width, sketch.height) * 0.018)
        fillColor: "transparent"
        joinStyle: ShapePath.MiterJoin
        capStyle: ShapePath.FlatCap
        PathSvg { path: sketch.svg }
    }

    readonly property string svg: {
        const w = width, h = height
        if (w <= 0 || h <= 0)
            return ""
        let state = seed * 9301 + 49297
        const rnd = () => { state = (state * 9301 + 49297) % 233280; return state / 233280 }
        const f = v => (Math.round(v * 10) / 10).toString()
        let d = ""
        const move = (x, y) => { d += "M" + f(x) + " " + f(y) }
        const line = (x, y) => { d += "L" + f(x) + " " + f(y) }
        const rect = (x, y, rw, rh) => { move(x, y); line(x + rw, y); line(x + rw, y + rh); line(x, y + rh); line(x, y) }
        const pad = w * 0.06
        const ground = h * 0.96
        move(0, ground); line(w, ground)

        let x = pad
        if (kind === "industrial") {
            // A hall with a saw-tooth roof, then chimneys.
            const hallW = w * (0.55 + rnd() * 0.15)
            const wallTop = ground - h * (0.3 + rnd() * 0.1)
            const teeth = 3 + Math.floor(rnd() * 2)
            const tw = hallW / teeth
            move(x, ground); line(x, wallTop)
            for (let i = 0; i < teeth; ++i) {
                line(x + tw * i, wallTop - h * 0.16)
                line(x + tw * (i + 1), wallTop)
            }
            line(x + hallW, ground)
            for (let i = 0; i < teeth; ++i)
                rect(x + tw * i + tw * 0.25, wallTop + (ground - wallTop) * 0.3, tw * 0.5, (ground - wallTop) * 0.3)
            x += hallW + w * 0.04
            const stacks = 1 + Math.floor(rnd() * 2)
            for (let i = 0; i < stacks && x < w - pad; ++i) {
                const sw = w * 0.07
                const top = h * (0.08 + rnd() * 0.15)
                move(x, ground); line(x + sw * 0.15, top); line(x + sw * 0.85, top); line(x + sw, ground)
                x += sw + w * 0.06
            }
            if (x < w - pad - w * 0.12) {
                const top = ground - h * (0.35 + rnd() * 0.15)
                rect(x, top, w - pad - x, ground - top)
            }
            return d
        }

        while (x < w - pad - w * 0.15) {
            const bw = Math.min(w - pad - x, w * (0.26 + rnd() * 0.16))
            if (kind === "commercial") {
                // A shop: flat roof, shop window, awning, windows above.
                const top = ground - h * (0.5 + rnd() * 0.35)
                rect(x, top, bw, ground - top)
                const shopTop = ground - (ground - top) * 0.38
                rect(x + bw * 0.12, shopTop, bw * 0.76, (ground - shopTop) * 0.8)
                // awning
                move(x + bw * 0.06, shopTop - h * 0.02)
                const n = 4
                for (let i = 1; i <= n; ++i)
                    line(x + bw * 0.06 + bw * 0.88 * i / n, shopTop - h * (i % 2 ? 0.07 : 0.02))
                const floors = Math.max(1, Math.floor((shopTop - top) / (h * 0.16)))
                for (let fl = 0; fl < floors; ++fl) {
                    const wy = top + (shopTop - top) * (fl + 0.25) / (floors + 0.3)
                    rect(x + bw * 0.18, wy, bw * 0.2, h * 0.07)
                    rect(x + bw * 0.62, wy, bw * 0.2, h * 0.07)
                }
            } else {
                // A house: walls, a gable roof, sometimes a chimney.
                const wallTop = ground - h * (0.3 + rnd() * 0.2)
                const peak = wallTop - h * (0.16 + rnd() * 0.12)
                move(x, ground); line(x, wallTop); line(x + bw / 2, peak); line(x + bw, wallTop); line(x + bw, ground)
                if (rnd() > 0.5) {
                    const cx = x + bw * 0.7
                    const cy = peak + (wallTop - peak) * 0.4
                    move(cx, cy); line(cx, cy - h * 0.12); line(cx + bw * 0.1, cy - h * 0.12); line(cx + bw * 0.1, cy + h * 0.04)
                }
                rect(x + bw * 0.15, wallTop + (ground - wallTop) * 0.25, bw * 0.22, h * 0.08)
                rect(x + bw * 0.6, ground - (ground - wallTop) * 0.55, bw * 0.2, (ground - wallTop) * 0.55)
            }
            x += bw + (rnd() > 0.5 ? w * 0.03 : 0)
        }
        return d
    }
}
