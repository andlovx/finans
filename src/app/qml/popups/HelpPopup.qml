// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// What the game menu's views and settings do, with their keys, and what the
// mouse does: H, or Help → Controls in the game menu. The rules of the game
// are RulesPopup (F1).
FinansDialog {
    id: popup

    function toggle() {
        if (visible)
            close()
        else
            open()
    }

    width: Math.min(720, parent ? parent.width - 60 : 720)
    height: Math.min(760, parent ? parent.height - 60 : 760)
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    title: qsTr("Controls")
    subtitle: qsTr("Keys, views and settings")
    icon: "qrc:/finans/icon/finans.png"
    accent: Theme.accent
    closable: true
    opaque: true // a lot of text to read

    // Sections: {title, rows: [{key, name, text}]}. The names are those of
    // the game menu.
    readonly property var sections: [
        { title: qsTr("Views"), rows: [
            { key: "1", name: qsTr("Overview"), text: qsTr("The whole board, fitted to the window.") },
            { key: "2", name: qsTr("Follow"), text: qsTr("Zooms in on the piece whose turn it is and follows it.") },
            { key: "3", name: qsTr("Director"), text: qsTr("Automatic camera (the default): the whole board between turns, following a piece while it walks.") },
            { key: "4", name: qsTr("Free"), text: qsTr("Drag to move the board, scroll to zoom, double-click a square to zoom in on it.") },
            { key: "5", name: qsTr("Fill window"), text: qsTr("The whole board, stretched to fill the window.") },
            { key: "6", name: qsTr("Driver's seat"), text: qsTr("On the 3D board: ride in the vehicle whose turn it is and look out of its front. Drag to look round.") },
            { key: "+ / −", name: qsTr("Zoom"), text: qsTr("Zooms in or out.") },
        ]},
        { title: qsTr("Board"), rows: [
            { key: "T", name: qsTr("Tilt"), text: qsTr("Leans the board back, as if you sat at the table.") },
            { key: "Q / E", name: qsTr("Turn board"), text: qsTr("Turns the board a quarter turn left or right, to see it from another side. On the 3D board, drag with the right mouse button (or Ctrl and the left) to turn and lean it freely.") },
            { key: "R", name: qsTr("Turn back"), text: qsTr("Turns the board back to how it is printed, GO at the bottom right.") },
            { key: "B", name: qsTr("3D board"), text: qsTr("The board, pieces and buildings in 3D. Off, a flat board.") },
            { key: "G", name: qsTr("Glossy pieces"), text: qsTr("Polished pieces that shine (3D board).") },
            { key: "C", name: qsTr("Driver's cab"), text: qsTr("In the driver's seat: the inside of your vehicle round the view.") },
            { key: "I", name: qsTr("Room round the board"), text: qsTr("In the driver's seat: the table, the room and its furniture round the board. Off, the board lies in the dark.") },
        ]},
        { title: qsTr("Window"), rows: [
            { key: "P", name: qsTr("Narrow side panel"), text: qsTr("A narrower side panel, leaving more room for the board.") },
            { key: "D", name: qsTr("Dock side panel"), text: qsTr("The side panel beside the board instead of over it.") },
            { key: "S", name: qsTr("Status bar"), text: qsTr("The line at the bottom with the latest event.") },
            { key: "M", name: qsTr("Sounds"), text: qsTr("Sounds for the dice, your turn, deals, cards, prison, prizes and the winner.") },
            { key: "F11", name: qsTr("Full screen"), text: qsTr("Switches full screen on and off.") },
        ]},
        { title: qsTr("Game"), rows: [
            { key: qsTr("Space"), name: qsTr("Roll"), text: qsTr("Rolls the dice when it is your turn.") },
            { key: "F1", name: qsTr("Rules"), text: qsTr("The rules of the original game; Ctrl+F searches them.") },
            { key: "Ctrl+S", name: qsTr("Save game…"), text: qsTr("Saves the game, to continue it another day from Saved games.") },
            { key: "H", name: qsTr("Controls"), text: qsTr("This list.") },
        ]},
        { title: qsTr("Mouse"), rows: [
            { key: "", name: qsTr("Click a square"), text: qsTr("Shows its deed: the price, the rent and who owns it.") },
            { key: "", name: qsTr("Click a player"), text: qsTr("Shows everything the player owns.") },
            { key: "", name: qsTr("Click a card pile"), text: qsTr("Shows all the cards of Finanstidningen or Börstips, to browse.") },
        ]},
    ]

    ScrollView {
        id: scroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: scroll.availableWidth - (scroll.ScrollBar.vertical.visible ? 14 : 0)
            spacing: 4

            Repeater {
                model: popup.sections
                ColumnLayout {
                    id: section
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.topMargin: index > 0 ? 16 : 0
                    spacing: 6

                    // Above the entries' 14 px names: the top level of the list.
                    Text {
                        text: section.modelData.title
                        font.pixelSize: 16
                        font.bold: true
                        color: Theme.accent
                    }
                    Repeater {
                        model: section.modelData.rows
                        RowLayout {
                            id: row
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 12

                            // The key, as on a keycap.
                            Item {
                                Layout.preferredWidth: 64
                                Layout.alignment: Qt.AlignTop
                                implicitHeight: 24
                                Rectangle {
                                    visible: row.modelData.key !== ""
                                    width: Math.max(24, keyText.implicitWidth + 12)
                                    height: 24
                                    radius: 5
                                    color: Theme.surfaceRaised
                                    border.color: Theme.accent
                                    Text {
                                        id: keyText
                                        anchors.centerIn: parent
                                        text: row.modelData.key
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: Theme.surfaceText
                                    }
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Text {
                                    Layout.fillWidth: true
                                    text: row.modelData.name
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: Theme.surfaceText
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: row.modelData.text
                                    wrapMode: Text.WordWrap
                                    font.pixelSize: 13
                                    color: Theme.surfaceTextDim
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
