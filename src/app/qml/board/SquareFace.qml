// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// What is printed on a square, laid out like the original board: plots with
// a header, a street band and a drawing of the buildings; move squares with a
// big arrow; the bank's squares with zigzag edging. The face fills the label
// box of the square, already turned the way its text reads. Things that sit
// next to the number strip on the original (the drawing, the price) sit next
// to it here too.
Item {
    id: squareFace
    required property var sq

    readonly property string side: sq.stripSide || "bottom"
    readonly property color ink: Theme.textColor(sq.type)
    readonly property real pad: Math.min(width, height) * 0.06

    readonly property string style: {
        switch (sq.type) {
        case "property":
            return sq.kind === "enterprise" ? "place" : "plot"
        case "inheritedLot":
            return "place"
        case "moveTo":
        case "extraThrow":
            return "arrow"
        case "finanstidningen":
        case "borstips":
            return sq.movesOn ? "arrow" : "card"
        case "permit":
            return "permit"
        case "bankDay":
            return "bankDay"
        case "stockDividendAll":
        case "stockLevy":
        case "payDividendToOthers":
        case "freeStock":
        case "freeBond":
        case "smallBondDraw":
        case "bondAuction":
            return "bank"
        case "start":
            return "start"
        case "prison":
            return sq.picture ? "prison" : "text"
        case "goToPrison":
            return sq.picture ? "hand" : "text"
        default:
            return "text"
        }
    }

    // The part of the box from a to b (0–1), counted from the side away from
    // the strip towards it.
    function part(a, b) {
        switch (side) {
        case "top": return Qt.rect(0, height * (1 - b), width, height * (b - a))
        case "right": return Qt.rect(width * a, 0, width * (b - a), height)
        case "left": return Qt.rect(width * (1 - b), 0, width * (b - a), height)
        default: return Qt.rect(0, height * a, width, height * (b - a))
        }
    }
    readonly property bool sideways: side === "left" || side === "right"

    // Keeps "40 %" and "4 500 kr" on one line, and lets a few long Swedish
    // words break as on the original: FINANS-TIDNING, KAPPLÖPNINGS-BANA.
    // Other languages mark such breaks in their texts with a soft hyphen
    // (U+00AD), which the rest of the game does not show.
    function printText(text) {
        return text.replace(/(\d) (?=[%\d]|kr)/g, "$1\u00a0")
                   .replace(/\u00ad/g, "-\u200b")
                   .replace(/(finans|kapplöpnings|obligations|gratis|central|högst)(tidning|bana|dragning|obligation|aktie|station|bjudande)/gi,
                            "$1-\u200b$2")
    }

    function kindName(kind) {
        switch (kind) {
        case "residential": return qsTr("House plot")
        case "commercial": return qsTr("Shop plot")
        case "industrial": return qsTr("Industrial plot")
        default: return ""
        }
    }

    // Not sized to the face: a Loader would resize its item and override the
    // size each face works out for itself. The faces are in faces/.
    Loader {
        sourceComponent: {
            switch (squareFace.style) {
            case "plot": return plot
            case "place": return place
            case "arrow": return arrow
            case "card": return card
            case "permit": return permit
            case "bankDay": return bankDay
            case "bank": return bank
            case "start": return start
            case "prison": return prison
            case "hand": return hand
            default: return plain
            }
        }
    }
    Component { id: plot; PlotFace { face: squareFace } }
    Component { id: place; PlaceFace { face: squareFace } }
    Component { id: arrow; ArrowFace { face: squareFace } }
    Component { id: card; CardFace { face: squareFace } }
    Component { id: permit; PermitFace { face: squareFace } }
    Component { id: bankDay; BankDayFace { face: squareFace } }
    Component { id: bank; BankFace { face: squareFace } }
    Component { id: start; StartFace { face: squareFace } }
    Component { id: prison; PrisonFace { face: squareFace } }
    Component { id: hand; HandFace { face: squareFace } }
    Component { id: plain; PlainFace { face: squareFace } }
}
