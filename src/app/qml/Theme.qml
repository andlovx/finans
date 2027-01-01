// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Singleton
import QtQuick

// Colours lifted from the original 1950s board.
QtObject {
    readonly property color table: "#3a2a1f"
    readonly property color boardBase: "#121519" // the black print between the squares
    readonly property color boardEdge: "#4f6f96"
    readonly property color paper: "#f3e9cf"
    readonly property color ink: "#13151a"
    readonly property color accent: "#e0662a"
    readonly property color navy: "#24324a"
    readonly property color panel: "#f4ecd8"
    readonly property color panelDark: "#e3d6b5"

    // Dark, slightly see-through surfaces shared by the side panel, the
    // game menu and popups over the board.
    readonly property color surface: Qt.rgba(0.075, 0.09, 0.125, 0.94)
    readonly property color surfaceRaised: Qt.rgba(1, 1, 1, 0.06)
    readonly property color surfaceHover: Qt.rgba(1, 1, 1, 0.10)
    readonly property color surfaceSelected: Qt.rgba(1, 1, 1, 0.14)
    readonly property color surfaceBorder: Qt.rgba(1, 1, 1, 0.14)
    readonly property color surfaceText: "#ece7dc"
    readonly property color surfaceTextDim: "#9aa4b4"
    readonly property color surfaceNegative: "#ff8a7a"
    // Buttons that go back or leave, beside the accent-coloured main action.
    readonly property color buttonNeutral: "#4b5566"
    // Space between a dialog's frame and its content; less on a phone.
    readonly property int dialogPadding: phone ? 16 : 24
    // A phone: Android on a screen less than 600 wide on its short side.
    // There the start pages fill the screen.
    readonly property bool phone: Qt.platform.os === "android" && Qt.application.screens.length > 0
                                  && Math.min(Qt.application.screens[0].width, Qt.application.screens[0].height) < 600
    // The cross on close and remove buttons and on mortgaged squares: "✕",
    // which Android's fonts do not have; there the plain "×".
    readonly property string cross: Qt.platform.os === "android" ? "\u00d7" : "\u2715"
    // Whether the board's drawings (resources/pictures, SVG) get mipmaps.
    // Not on Android: there making them fails (GL_INVALID_OPERATION), and a
    // picture without them is not drawn at all.
    readonly property bool pictureMipmaps: Qt.platform.os !== "android"

    // Taken from photos in warm indoor light, then shifted towards blue.
    readonly property color plotYellow: "#eec94c"
    readonly property color stripYellow: "#f4d04c"
    readonly property color tidningOrange: "#d07b3c"
    readonly property color tipsPink: "#e9aba4"
    readonly property color arrowGreen: "#3f8a6c"
    readonly property color dividendBlue: "#4a7bbf"
    readonly property color bankRed: "#cc4a3c"
    readonly property color cream: "#eeeadc"

    // The condensed sans-serif of the board print, bundled in resources/fonts.
    readonly property string printFont: "IBM Plex Sans Condensed"

    function squareColor(type, kind) {
        switch (type) {
        case "property": return kind === "enterprise" ? cream : plotYellow
        case "finanstidningen": return tidningOrange
        case "borstips": return tipsPink
        case "moveTo":
        case "extraThrow": return arrowGreen
        case "prison": return "#b57444"
        case "start": return "#cddbe8"
        case "stockDividendAll":
        case "stockLevy":
        case "payDividendToOthers":
        case "freeStock": return dividendBlue
        case "permit":
        case "bondAuction":
        case "freeBond":
        case "smallBondDraw":
        case "bankDay": return bankRed
        default: return cream
        }
    }

    function textColor(type) {
        return (type === "permit" || type === "bondAuction" || type === "freeBond"
                || type === "smallBondDraw" || type === "bankDay") ? "#fff6e8" : ink
    }

    // Coloured street band, like on the original plots.
    function groupColor(kind) {
        switch (kind) {
        case "residential": return "#357a64"
        case "commercial": return "#b4443a"
        case "industrial": return "#3a67ad"
        default: return "transparent"
        }
    }

    // The buildings, coloured by kind as in the original box: green houses,
    // red shops, black factories. Who owns a plot shows in its frame.
    function buildingColor(kind) {
        switch (kind) {
        case "shop": return "#c0463a"
        case "factory": return "#33363d"
        default: return "#2f8f7a"
        }
    }
}
