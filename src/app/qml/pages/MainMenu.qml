// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Page {
    id: page
    background: Rectangle { color: Theme.table }

    // Striped border reminiscent of the box cover. Sized to what it holds,
    // and scaled down as a whole when the window is smaller, so the buttons
    // never spill over the border.
    DialogBackground {
        id: card
        // The stripes and the space between them and the content.
        readonly property real band: 52
        anchors.centerIn: parent
        width: 560
        height: column.implicitHeight + 2 * band
        scale: Math.min(1, (parent.width - 32) / width, (parent.height - 32) / height)

        Repeater {
            model: 2
            Row {
                y: index === 0 ? 10 : parent.height - 34
                x: 10
                spacing: 6
                Repeater {
                    model: Math.max(0, Math.floor((parent.parent.width - 20) / 10))
                    Rectangle { width: 4; height: 24; color: Theme.surfaceBorder }
                }
            }
        }

        ColumnLayout {
            id: column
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
                color: Theme.surfaceTextDim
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
                Text { text: qsTr("Language:"); color: Theme.surfaceText; font.pixelSize: 15 }
                ComboBox {
                    id: languageBox
                    // Each language by its own name.
                    model: GameController.languages
                    textRole: "name"
                    valueRole: "code"
                    // Follows the language, which the saved setting may change
                    // after the page is built.
                    function show() { currentIndex = indexOfValue(GameController.language) }
                    Component.onCompleted: show()
                    onActivated: GameController.language = currentValue
                    Connections {
                        target: GameController
                        function onLanguageChanged() { languageBox.show() }
                    }
                }
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Rules")
                tint: Theme.buttonNeutral
                onClicked: page.ApplicationWindow.window.toggleRules()
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Quit")
                tint: Theme.buttonNeutral
                onClicked: Qt.quit()
            }
        }
    }
}
