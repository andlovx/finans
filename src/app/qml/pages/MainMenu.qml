import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Page {
    id: page
    background: Rectangle { color: Theme.table }

    // Striped border reminiscent of the box cover.
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width * 0.6, 560)
        height: Math.min(parent.height * 0.85, 640)
        color: Theme.paper
        radius: 4
        border.color: Theme.navy
        border.width: 3

        Repeater {
            model: 2
            Row {
                y: index === 0 ? 10 : parent.height - 34
                x: 10
                spacing: 6
                Repeater {
                    model: Math.max(0, Math.floor((parent.parent.width - 20) / 10))
                    Rectangle { width: 4; height: 24; color: Theme.navy }
                }
            }
        }

        ColumnLayout {
            anchors.centerIn: parent
            width: parent.width * 0.7
            spacing: 14

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "FINANS"
                font.pixelSize: 84
                font.bold: true
                font.letterSpacing: 6
                color: Theme.accent
                style: Text.Raised
                styleColor: "#7a3010"
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                Layout.bottomMargin: 18
                text: qsTr("Plots, shares and bonds")
                font.pixelSize: 18
                font.italic: true
                color: Theme.navy
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("New local game")
                onClicked: page.StackView.view.push(Qt.resolvedUrl("NewGamePage.qml"), { lan: false })
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Host LAN game")
                tint: Theme.dividendBlue
                onClicked: page.StackView.view.push(Qt.resolvedUrl("NewGamePage.qml"), { lan: true })
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Join LAN game")
                tint: Theme.dividendBlue
                onClicked: page.StackView.view.push(Qt.resolvedUrl("JoinGamePage.qml"))
            }
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 10
                spacing: 8
                Text { text: qsTr("Language:"); color: Theme.ink; font.pixelSize: 15 }
                ComboBox {
                    model: [ { value: "sv", text: "Svenska" }, { value: "en", text: "English" } ]
                    textRole: "text"
                    valueRole: "value"
                    Component.onCompleted: currentIndex = indexOfValue(GameController.language)
                    onActivated: GameController.language = currentValue
                }
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Rules")
                tint: "#6b5b47"
                onClicked: page.ApplicationWindow.window.toggleRules()
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Quit")
                tint: "#6b5b47"
                onClicked: Qt.quit()
            }
        }
    }
}
