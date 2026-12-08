import QtQuick
import Finans

// What is printed on a square, laid out like the original board: plots with
// a header, a street band and a drawing of the buildings; move squares with a
// big arrow; the bank's squares with zigzag edging. The face fills the label
// box of the square, already turned the way its text reads. Things that sit
// next to the number strip on the original (the drawing, the price) sit next
// to it here too.
Item {
    id: face
    required property var sq
    property double pool: 0 // entrance money waiting on an amusement place (rule g)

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
    function print(text) {
        return text.replace(/(\d) (?=[%\d]|kr)/g, "$1\u00a0")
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

    // Board print: condensed, centred, as large as fits its box (up to
    // `size`), wrapped at spaces and never inside a word. Text.Fit is not
    // used: it lets a wrapped line run past the box now and then.
    component Print: Text {
        id: print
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
            font.family: print.font.family
            font.weight: print.font.weight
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

    // The price, or the entrance money waiting on the place instead.
    component PriceTag: Item {
        property rect box
        x: box.x; y: box.y; width: box.width; height: box.height
        Print {
            box: Qt.rect(0, 0, parent.width, parent.height)
            visible: face.sq.price > 0 && face.pool <= 0
            text: face.print(GameController.formatMoney(face.sq.price))
            size: 10
        }
        Rectangle {
            visible: face.pool > 0
            anchors.centerIn: parent
            width: Math.min(parent.width, poolText.implicitWidth + 8)
            height: poolText.implicitHeight + 2
            radius: height / 2
            color: Theme.ink
            Text {
                id: poolText
                anchors.centerIn: parent
                text: GameController.formatMoney(face.pool)
                font.family: Theme.printFont
                font.pixelSize: Math.max(5, Math.min(10, face.height * 0.18))
                font.bold: true
                color: Theme.paper
            }
        }
    }

    // One of our drawings (resources/pictures), fitted into its box.
    component Picture: Image {
        property rect box
        property real inset: face.pad * 0.5
        x: box.x + inset
        y: box.y + inset
        width: Math.max(1, box.width - 2 * inset)
        height: Math.max(1, box.height - 2 * inset)
        source: face.sq.picture || ""
        fillMode: Image.PreserveAspectFit
        // Drawn sharp enough for the closest camera.
        sourceSize: Qt.size(Math.ceil(width * 5), Math.ceil(height * 5))
        smooth: true
        mipmap: true
        asynchronous: true
    }

    // Not sized to the face: a Loader would resize its item and override the
    // size each face works out for itself.
    Loader {
        sourceComponent: {
            switch (face.style) {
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

    // A plot: type and price, the street band, the buildings.
    Component {
        id: plot
        Item {
            readonly property real h: face.sideways ? 0.4 : 0.3 // more room for the type when side by side
            readonly property rect head: face.part(0, h)
            readonly property rect band: face.part(h, h + 0.13)
            readonly property rect pic: face.part(h + 0.13, 1)
            Print {
                box: parent.head
                text: face.print(face.kindName(face.sq.kind).toUpperCase() + "\n" + GameController.formatMoney(face.sq.price))
                font.weight: Font.Bold
            }
            Rectangle {
                x: parent.band.x; y: parent.band.y; width: parent.band.width; height: parent.band.height
                color: Theme.groupColor(face.sq.kind)
                Text {
                    anchors.centerIn: parent
                    width: (face.sideways ? parent.height : parent.width) - face.pad
                    height: (face.sideways ? parent.width : parent.height) * 0.9
                    rotation: face.sideways ? -90 : 0
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    fontSizeMode: Text.Fit
                    minimumPixelSize: 3
                    font.pixelSize: 10
                    font.family: Theme.printFont
                    font.weight: Font.DemiBold
                    text: face.sq.name
                    color: Theme.cream
                }
            }
            BuildingSketch {
                x: parent.pic.x + face.pad * 0.6
                y: parent.pic.y + face.pad * 0.6
                width: parent.pic.width - face.pad * 1.2
                height: parent.pic.height - face.pad * 1.2
                kind: face.sq.kind
                seed: face.sq.number
            }
        }
    }

    // A traffic or amusement place: the name, its picture, the price. On a
    // squat square (the amusement places) the picture comes first and the
    // name and price sit together by the strip, as on the original.
    Component {
        id: place
        Item {
            readonly property bool squat: !face.sideways && face.height < face.width * 1.4
            readonly property bool drawn: !!face.sq.picture && !face.sideways
            Print {
                box: face.sideways ? face.part(0, 0.5)
                                   : !parent.drawn ? face.part(0, 0.26)
                                   : parent.squat ? face.part(0.56, 0.8) : face.part(0, 0.22)
                text: face.print(face.sq.name.toUpperCase())
                font.weight: Font.Bold
            }
            Picture {
                visible: parent.drawn
                box: parent.squat ? face.part(0.02, 0.58)
                                  : face.sq.price > 0 ? face.part(0.21, 0.8) : face.part(0.21, 0.97)
            }
            PriceTag { box: face.sideways ? face.part(0.5, 1) : face.part(0.8, 1) }
        }
    }

    // The prison: a barred window in a brick wall, the text on the bricks.
    Component {
        id: prison
        Item {
            width: face.width
            height: face.height
            clip: true
            Image {
                anchors.fill: parent
                source: face.sq.picture
                fillMode: Image.PreserveAspectCrop
                verticalAlignment: Image.AlignTop
                sourceSize: Qt.size(Math.ceil(face.width * 5), Math.ceil(face.width * 5))
                smooth: true
                mipmap: true
                asynchronous: true
            }
            Print {
                box: face.part(0.48, 1)
                text: face.print(face.sq.name.replace(" – ", "\n"))
                font.weight: Font.Bold
                color: Theme.ink
            }
        }
    }

    // Go to prison: what to do, the pointing hand, and the comfort after it.
    Component {
        id: hand
        Item {
            readonly property var parts: face.sq.name.split(/,\s*/)
            Print {
                box: face.part(0, 0.32)
                text: face.print(parent.parts[0].toUpperCase())
                font.weight: Font.Bold
            }
            Picture { box: face.part(0.32, 0.58) }
            Print {
                box: face.part(0.58, 1)
                text: face.print(parent.parts.slice(1).join(", "))
            }
        }
    }

    // Move on: the big yellow arrow along the track, pointing the way the
    // player goes: forward, or back on the "go back" squares.
    Component {
        id: arrow
        Item {
            BlockArrow {
                id: arrowShape
                x: face.pad * 0.6
                y: face.pad * 0.6
                width: face.width - face.pad * 1.2
                height: face.height - face.pad * 1.2
                direction: face.sq.movesBack ? ({ bottom: "up", top: "down", right: "left", left: "right" })[face.sq.forwardSide]
                                             : ({ bottom: "down", top: "up", right: "right", left: "left" })[face.sq.forwardSide]
            }
            Print {
                box: Qt.rect(arrowShape.x + arrowShape.shaftRect.x, arrowShape.y + arrowShape.shaftRect.y,
                             arrowShape.shaftRect.width, arrowShape.shaftRect.height)
                text: face.print(face.sq.name)
                color: Theme.ink
            }
        }
    }

    // Take a card: bold capitals.
    Component {
        id: card
        Print {
            box: Qt.rect(face.pad, face.pad, face.width - 2 * face.pad, face.height - 2 * face.pad)
            text: face.print(face.sq.name.toUpperCase())
            font.weight: Font.Bold
            size: 12
        }
    }

    // Site permit: a big letter.
    Component {
        id: permit
        Item {
            readonly property bool row: face.width > face.height * 1.2
            Print {
                box: parent.row ? Qt.rect(0, 0, face.width * 0.55, face.height * 0.4)
                                : Qt.rect(0, 0, face.width, face.height * 0.2)
                text: qsTr("Site permit").toUpperCase()
                font.weight: Font.Bold
                size: 9
            }
            Print {
                box: parent.row ? Qt.rect(face.width * 0.5, 0, face.width * 0.5, face.height)
                                : Qt.rect(0, face.height * 0.2, face.width, face.height * 0.5)
                text: face.sq.permit
                font.weight: Font.Bold
                size: 60
            }
            Print {
                box: parent.row ? Qt.rect(0, face.height * 0.4, face.width * 0.55, face.height * 0.6)
                                : Qt.rect(0, face.height * 0.7, face.width, face.height * 0.3)
                text: qsTr("to the first player to get here")
                size: 8
            }
        }
    }

    // Square 60: three bands, one for each thing that happens there.
    Component {
        id: bankDay
        Column {
            readonly property var parts: face.sq.name.split(" · ")
            Repeater {
                model: parent.parts
                Rectangle {
                    required property string modelData
                    required property int index
                    width: face.width
                    height: face.height / Math.max(1, face.sq.name.split(" · ").length)
                    color: [Theme.bankRed, Theme.cream, Theme.dividendBlue][index % 3]
                    border.color: Theme.ink
                    border.width: 0.5
                    Print {
                        box: Qt.rect(0, 0, parent.width, parent.height)
                        text: face.print(parent.modelData)
                        color: parent.index === 0 ? Theme.textColor("bankDay") : Theme.ink
                    }
                }
            }
        }
    }

    // The bank's blue and red squares: zigzag edging along the two sides
    // that face the neighbouring squares.
    Component {
        id: bank
        Item {
            readonly property bool wide: face.sq.forwardSide === "left" || face.sq.forwardSide === "right"
            readonly property real edge: Math.min(face.width, face.height) * 0.07
            readonly property real inset: Math.min(face.width, face.height) * 0.025
            Zigzag {
                x: parent.wide ? parent.inset : face.pad
                y: parent.wide ? face.pad : parent.inset
                width: parent.wide ? parent.edge : face.width - 2 * face.pad
                height: parent.wide ? face.height - 2 * face.pad : parent.edge
            }
            Zigzag {
                x: parent.wide ? face.width - parent.inset - parent.edge : face.pad
                y: parent.wide ? face.pad : face.height - parent.inset - parent.edge
                width: parent.wide ? parent.edge : face.width - 2 * face.pad
                height: parent.wide ? face.height - 2 * face.pad : parent.edge
            }
            Print {
                readonly property real m: parent.inset + parent.edge
                box: parent.wide ? Qt.rect(m, 0, face.width - 2 * m, face.height)
                                 : Qt.rect(0, m, face.width, face.height - 2 * m)
                text: face.print(face.sq.name)
            }
        }
    }

    // Start: the walking couple, and big letters over them.
    Component {
        id: start
        Item {
        width: face.width
        height: face.height
        clip: true
        Image {
            visible: !!face.sq.picture
            anchors.fill: parent
            source: face.sq.picture || ""
            fillMode: Image.PreserveAspectCrop
            verticalAlignment: Image.AlignBottom
            horizontalAlignment: Image.AlignHCenter
            sourceSize: Qt.size(Math.ceil(face.width * 5), Math.ceil(face.width * 5))
            smooth: true
            mipmap: true
            asynchronous: true
        }
        Text {
            x: face.pad
            y: face.pad
            width: face.width - 2 * face.pad
            height: (face.sq.picture ? face.height * 0.42 : face.height) - 2 * face.pad
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            fontSizeMode: Text.Fit
            font.pixelSize: 40
            font.family: Theme.printFont
            font.bold: true
            text: face.sq.name
            color: face.sq.picture ? Theme.cream : Theme.stripYellow
            style: Text.Outline
            styleColor: Theme.ink
        }
        }
    }

    Component {
        id: plain
        Print {
            box: Qt.rect(0, 0, face.width, face.height)
            text: face.print(face.sq.name)
        }
    }
}
