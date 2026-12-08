import QtQuick
import QtQuick.Controls
import Finans

// Shows a drawn Finanstidningen / Börstips card for a few seconds.
Popup {
    id: popup
    property string deck: "finanstidningen"
    property string title
    property string text
    property string playerName

    function showCard(deckName, cardTitle, cardText, who) {
        deck = deckName
        title = cardTitle
        text = cardText
        playerName = who
        open()
        closeTimer.restart()
    }

    anchors.centerIn: Overlay.overlay
    width: 380
    height: 260
    modal: false
    closePolicy: Popup.CloseOnPressOutside | Popup.CloseOnEscape
    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "scale"; from: 0.6; to: 1; duration: 220; easing.type: Easing.OutBack }
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 180 }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 200 } }

    Timer { id: closeTimer; interval: 5000; onTriggered: popup.close() }

    background: Rectangle {
        radius: 8
        color: popup.deck === "borstips" ? Theme.tipsPink : "#f0d9b0"
        border.color: popup.deck === "borstips" ? "#a5574a" : Theme.tidningOrange
        border.width: 3
    }

    contentItem: Column {
        spacing: 10
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: popup.deck === "borstips" ? qsTr("BÖRSTIPS") : qsTr("FINANSTIDNINGEN")
            font.pixelSize: 24
            font.bold: true
            font.letterSpacing: 2
            color: Theme.navy
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: popup.playerName
            font.italic: true
            color: "#6b5b47"
        }
        Text {
            visible: popup.title.length > 0
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: popup.title
            font.pixelSize: 20
            font.bold: true
            color: Theme.ink
        }
        Text {
            width: parent.width
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            text: popup.text
            font.pixelSize: 17
            color: Theme.ink
        }
    }
}
