import QtQuick
import QtQuick.Shapes
import Finans

// One square of the board. Geometry comes from board_layout.json via
// GameController.square(); positions are in board units (board is 1000 x 1000).
Shape {
    id: root
    required property var sq
    property int owner: -1
    property color ownerColor: "transparent"
    property bool built: false
    property bool mortgaged: false // rule c: the deed is turned face down
    property double pool: 0 // rule g: entrance money waiting on an amusement place
    property bool highlighted: false
    readonly property bool hovered: hover.hovered
    signal activated(int number)
    signal focusRequested(int number)

    x: sq.x
    y: sq.y
    width: sq.width
    height: sq.height
    containsMode: Shape.FillContains

    readonly property var points: {
        const pts = sq.polygon.map(p => Qt.point(p.x - sq.x, p.y - sq.y))
        pts.push(pts[0])
        return pts
    }
    // This square's piece of the yellow number strip beside the track.
    readonly property var stripPoints: {
        const pts = (sq.strip || []).map(p => Qt.point(p.x - sq.x, p.y - sq.y))
        if (pts.length > 0)
            pts.push(pts[0])
        return pts
    }

    ShapePath {
        fillColor: root.highlighted ? Qt.lighter(Theme.squareColor(root.sq.type, root.sq.kind), 1.25)
                                    : Theme.squareColor(root.sq.type, root.sq.kind)
        strokeColor: Theme.ink
        strokeWidth: 1.5
        joinStyle: ShapePath.MiterJoin
        PathPolyline { path: root.points }
    }
    ShapePath {
        fillColor: Theme.stripYellow
        strokeColor: root.stripPoints.length > 0 ? Theme.ink : "transparent"
        strokeWidth: 1.5
        joinStyle: ShapePath.MiterJoin
        PathPolyline { path: root.stripPoints }
    }

    Text {
        visible: root.stripPoints.length > 0
        x: root.sq.numberX - root.sq.x - width / 2
        y: root.sq.numberY - root.sq.y - height / 2
        rotation: root.sq.numberRotation
        text: root.sq.number
        font.family: Theme.printFont
        font.pixelSize: root.sq.numberSize * 0.78
        font.bold: true
        color: Theme.ink
    }

    HoverHandler { id: hover }
    TapHandler {
        onTapped: root.activated(root.sq.number)
        onDoubleTapped: root.focusRequested(root.sq.number)
    }

    // Label box, rotated like the print on the original board.
    Item {
        id: label
        width: root.sq.labelWidth * 0.92
        height: root.sq.labelHeight * 0.88
        x: root.sq.labelX - root.sq.x - width / 2
        y: root.sq.labelY - root.sq.y - height / 2
        rotation: root.sq.labelRotation

        Rectangle {
            visible: root.sq.type === "property"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: parent.height * 0.08
            height: Math.max(4, parent.height * 0.16)
            color: Theme.groupColor(root.sq.kind)
        }

        Column {
            anchors.centerIn: parent
            width: parent.width
            spacing: 1
            // Squares without a strip piece show their number here.
            Text {
                visible: root.stripPoints.length === 0
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: root.sq.number
                font.family: Theme.printFont
                font.pixelSize: Math.max(6, Math.min(14, label.height * 0.26))
                font.bold: true
                color: Theme.textColor(root.sq.type)
            }
            Text {
                width: parent.width
                height: label.height * 0.42
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.Wrap
                fontSizeMode: Text.Fit
                minimumPixelSize: 4
                font.pixelSize: Math.max(5, Math.min(12, label.height * 0.22))
                maximumLineCount: 4
                elide: Text.ElideRight
                font.family: Theme.printFont
                font.weight: Font.DemiBold
                text: root.sq.name
                color: Theme.textColor(root.sq.type)
            }
            Text {
                visible: root.sq.price > 0 && root.pool <= 0
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: Math.max(5, Math.min(11, label.height * 0.2))
                font.family: Theme.printFont
                font.weight: Font.DemiBold
                text: GameController.formatMoney(root.sq.price)
                color: Theme.ink
            }
            // Entrance money waiting on the place (rule g), instead of the price.
            Rectangle {
                visible: root.pool > 0
                anchors.horizontalCenter: parent.horizontalCenter
                width: poolText.implicitWidth + 8
                height: poolText.implicitHeight + 2
                radius: height / 2
                color: Theme.ink
                Text {
                    id: poolText
                    anchors.centerIn: parent
                    text: GameController.formatMoney(root.pool)
                    font.pixelSize: Math.max(5, Math.min(11, label.height * 0.2))
                    font.bold: true
                    color: Theme.paper
                }
            }
        }

        // Mortgaged: the plot is greyed over.
        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            visible: root.mortgaged
            radius: 3
            color: Qt.rgba(0.1, 0.1, 0.12, 0.45)
            Text {
                anchors.centerIn: parent
                rotation: -30
                text: qsTr("Mortgaged")
                font.pixelSize: Math.max(5, Math.min(12, parent.width * 0.16))
                font.bold: true
                color: Theme.paper
            }
        }

        // A house, shop or factory stands on the plot.
        Shape {
            id: buildingMark
            visible: root.built
            z: 1 // above the owner frame
            readonly property real u: Math.max(12, Math.min(label.width, label.height) * 0.38)
            width: u
            height: u
            x: label.width - u * 0.55
            y: -u * 0.45
            ShapePath {
                fillColor: root.ownerColor
                strokeColor: Theme.paper
                strokeWidth: 1.5
                joinStyle: ShapePath.MiterJoin
                PathPolyline {
                    readonly property real u: buildingMark.u
                    path: [Qt.point(0, u * 0.45), Qt.point(u * 0.5, 0), Qt.point(u, u * 0.45), Qt.point(u * 0.85, u * 0.45),
                           Qt.point(u * 0.85, u), Qt.point(u * 0.15, u), Qt.point(u * 0.15, u * 0.45), Qt.point(0, u * 0.45)]
                }
            }
        }

        // Owner frame
        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            visible: root.owner >= 0
            color: "transparent"
            radius: 3
            border.width: 4
            border.color: root.ownerColor
        }
    }
}
