import QtQuick
import QtQuick.Controls
import Finans

// What a square is, its price and owner: shown at the bottom left of the
// board when a square is clicked.
Popup {
    id: squareInfo
    property var sq: ({})
    function showSquare(n) {
        sq = GameController.square(n)
        open()
    }
    x: 16
    y: parent ? parent.height - height - 16 : 0
    width: 300
    padding: 14
    background: Rectangle { color: Theme.paper; radius: 6; border.color: Theme.ink }
    contentItem: Column {
        spacing: 4
        Text { text: qsTr("Square %1").arg(squareInfo.sq.number); font.bold: true; color: "#6b5b47" }
        Text { text: squareInfo.sq.name || ""; font.pixelSize: 20; font.bold: true; wrapMode: Text.WordWrap; width: 270; color: Theme.ink }
        Text { visible: (squareInfo.sq.note || "").length > 0; text: squareInfo.sq.note || ""; wrapMode: Text.WordWrap; width: 270; color: Theme.ink }
        Text { visible: squareInfo.sq.price > 0; text: qsTr("Price: %1").arg(GameController.formatMoney(squareInfo.sq.price || 0)); color: Theme.ink }
        Text {
            readonly property var owner: GameController.owners[squareInfo.sq.number]
            visible: owner !== undefined
            text: owner !== undefined && GameController.players[owner] ? qsTr("Owner: %1").arg(GameController.players[owner].name) : ""
            color: Theme.ink
        }
        Text { visible: squareInfo.sq.verified === false; text: qsTr("(Rule text not yet verified)"); font.italic: true; color: "#a04030" }
    }
}
