// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import Finans

// What the player whose turn it is can build (rule a), one row each: what
// and where, the rent it brings or the site permit it uses, and the price
// to click. In the side panel's "Build" box, and in BuildPopup beside the
// narrow panel.
ColumnLayout {
    id: list
    spacing: 6

    // The price was clicked (SidePanel.startBuild asks what it must first).
    signal buildRequested(var offer)
    // The pointer is on a row's plot, or 0 when it leaves.
    signal squarePointed(int square)
    // A row's plot, to show its details.
    signal detailsRequested(int square)

    property int pointed: 0
    function point(square) {
        pointed = square
        squarePointed(square)
    }
    Component.onDestruction: if (pointed > 0) squarePointed(0)
    onVisibleChanged: if (!visible && pointed > 0) point(0)

    Repeater {
        model: GameController.builds
        RowLayout {
            id: row
            required property var modelData
            Layout.fillWidth: true
            spacing: 8
            Component.onDestruction: if (list.pointed === modelData.square) list.point(0)
            // The plot: marked on the board while the pointer is on it,
            // its details shown; a click shows them too.
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                HoverHandler {
                    cursorShape: Qt.PointingHandCursor
                    onHoveredChanged: {
                        list.point(hovered ? row.modelData.square : 0)
                        if (hovered)
                            list.detailsRequested(row.modelData.square)
                    }
                }
                TapHandler {
                    onTapped: list.detailsRequested(row.modelData.square)
                }
                Text {
                    Layout.fillWidth: true
                    text: row.modelData.label
                    elide: Text.ElideRight
                    font.pixelSize: 14
                    font.bold: true
                    color: Theme.surfaceText
                }
                Text {
                    Layout.fillWidth: true
                    text: row.modelData.permit ? qsTr("Uses site permit %1").arg(row.modelData.permit)
                                               : qsTr("Rent then %1").arg(GameController.formatMoney(row.modelData.rent))
                    elide: Text.ElideRight
                    font.pixelSize: 12
                    color: Theme.surfaceTextDim
                }
            }
            // Built with a site permit: its letter.
            PermitBadge {
                permit: row.modelData.permit || ""
                inUse: row.modelData.permitInUse === true
            }
            FinansButton {
                text: GameController.formatMoney(row.modelData.price)
                font.pixelSize: 13
                padding: 6
                // Green when the cash pays; grey when loans and sales must
                // (rule b), asked first. What neither would pay for is not
                // listed.
                tint: row.modelData.affordable ? Theme.arrowGreen : Theme.buttonNeutral
                disabledColor: Theme.buttonNeutral
                Layout.preferredWidth: 92
                enabled: row.modelData.affordable || row.modelData.covered
                onClicked: list.buildRequested(row.modelData)
            }
        }
    }
}
