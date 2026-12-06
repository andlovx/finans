pragma Singleton
import QtQuick

// Colours lifted from the original 1950s board.
QtObject {
    readonly property color table: "#3a2a1f"
    readonly property color boardBase: "#1f2633"
    readonly property color boardEdge: "#3d5f8f"
    readonly property color paper: "#f3e9cf"
    readonly property color ink: "#1b1b1b"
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

    readonly property color plotYellow: "#f1c84b"
    readonly property color tidningOrange: "#d9822b"
    readonly property color tipsPink: "#f2b5a5"
    readonly property color arrowGreen: "#5e9e6e"
    readonly property color dividendBlue: "#5b8cc9"
    readonly property color bankRed: "#d64933"
    readonly property color cream: "#f5efe0"

    function squareColor(type, kind) {
        switch (type) {
        case "property": return kind === "enterprise" ? cream : plotYellow
        case "finanstidningen": return tidningOrange
        case "borstips": return tipsPink
        case "moveTo":
        case "extraThrow": return arrowGreen
        case "prison": return "#c77a3a"
        case "start": return plotYellow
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
        case "residential": return "#3f8f63"
        case "commercial": return "#c8413a"
        case "industrial": return "#3b6fb6"
        default: return "transparent"
        }
    }
}
