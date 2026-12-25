// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Board print: condensed, centred, as large as fits its box (up to
// `size`), wrapped at spaces and never inside a word. Text.Fit is not
// used: it lets a wrapped line run past the box now and then.
Text {
    id: boardPrint
    required property Item face // the SquareFace: pad and ink
    property rect box
    property real size: 11
    // Pixel sizes are whole numbers, so the text is laid out large and
    // scaled down to the fitted size.
    readonly property real availableWidth: Math.max(0, box.width - face.pad * 1.6)
    readonly property real availableHeight: Math.max(0, box.height - face.pad * 1.6)
    readonly property real base: 40
    readonly property real k: Math.max(0.01, fitted * 0.97 / base)
    scale: k
    width: availableWidth / k
    height: availableHeight / k
    x: box.x + (box.width - width) / 2
    y: box.y + (box.height - height) / 2
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    wrapMode: Text.WordWrap
    font.pixelSize: base
    font.family: Theme.printFont
    font.weight: Font.DemiBold
    // Unhinted, so letter widths scale exactly with the size: hinting
    // rounds them up at the small sizes of the overview.
    font.hintingPreference: Font.PreferNoHinting
    color: face.ink

    FontMetrics {
        id: fm
        font.family: boardPrint.font.family
        font.weight: boardPrint.font.weight
        font.hintingPreference: Font.PreferNoHinting
        font.pixelSize: 100
    }
    readonly property real fitted: {
        const w = availableWidth, h = availableHeight
        if (w <= 0 || h <= 0 || !text)
            return size
        const space = fm.advanceWidth(" ")
        const paragraphs = text.split("\n").map(p => p.split(/[ \u200b]+/).filter(x => x.length > 0)
                                                       .map(x => fm.advanceWidth(x)))
        const fits = s => {
            const k = s / 100
            let lines = 0
            for (const words of paragraphs) {
                let line = -1
                lines += 1
                for (const word of words) {
                    if (word * k > w)
                        return false
                    if (line < 0) {
                        line = word * k
                    } else if (line + (space + word) * k <= w) {
                        line += (space + word) * k
                    } else {
                        lines += 1
                        line = word * k
                    }
                }
            }
            return lines * fm.lineSpacing * k <= h
        }
        if (fits(size))
            return size
        let lo = 1, hi = size
        for (let i = 0; i < 12; ++i) {
            const mid = (lo + hi) / 2
            if (fits(mid))
                lo = mid
            else
                hi = mid
        }
        return lo
    }
}
