// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The base of every dialog over the game (see "Dialogs" in
// docs/DEVELOPMENT.md): the dark frame, a header with an optional picture,
// title, subtitle, badge and close button, a rule in the accent colour, and
// below it the content, laid out in a column. Theme.dialogPadding goes all
// round.
//
//     FinansDialog {
//         title: qsTr("Bank")
//         closable: true
//         Text { text: "…" }
//     }
//
// Centred and modal by default. A dialog that is not modal must keep presses
// away from the board: the frame does that.
Popup {
    id: dialog

    property string title
    property string subtitle
    property url icon            // a player's marker, say
    property color accent: Theme.surfaceBorder
    // Whether the frame takes the accent colour too, or only the rule below
    // the header.
    property bool accentFrame: true
    property bool opaque: false  // for long text
    property bool closable: false
    property bool draggable: false // move the dialog by its header
    property bool centred: true
    property alias badge: badgeHolder.data // shown after the subtitle
    property alias actions: actionHolder.data // buttons before the close button
    default property alias content: body.data

    signal dragged()

    parent: Overlay.overlay
    anchors.centerIn: centred ? parent : undefined
    modal: true
    dim: modal
    Overlay.modal: Shade {}
    padding: Theme.dialogPadding
    topPadding: Theme.dialogPadding - 4

    background: DialogBackground {
        accent: dialog.accentFrame ? dialog.accent : Theme.surfaceBorder
        opaque: dialog.opaque
        // Presses that a non-modal dialog does not use would reach the
        // board below, whose DragHandler would pan it.
        MouseArea {
            anchors.fill: parent
            enabled: !dialog.modal
            acceptedButtons: Qt.AllButtons
            preventStealing: true
            onWheel: (wheel) => wheel.accepted = true
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        Item {
            Layout.fillWidth: true
            implicitHeight: header.implicitHeight
            visible: dialog.title.length > 0 || dialog.closable

            MouseArea {
                anchors.fill: parent
                enabled: dialog.draggable
                preventStealing: true
                cursorShape: !enabled ? Qt.ArrowCursor : pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                property point start
                onPressed: (mouse) => start = Qt.point(mouse.x, mouse.y)
                onPositionChanged: (mouse) => {
                    dialog.x += mouse.x - start.x
                    dialog.y += mouse.y - start.y
                    dialog.dragged()
                }
            }

            RowLayout {
                id: header
                anchors.fill: parent
                spacing: 12
                Image {
                    visible: dialog.icon.toString().length > 0
                    source: dialog.icon
                    sourceSize: Qt.size(70, 40)
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        Layout.fillWidth: true
                        text: dialog.title
                        wrapMode: Text.WordWrap
                        font.pixelSize: 19
                        font.bold: true
                        color: Theme.surfaceText
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: dialog.subtitle.length > 0 || badgeHolder.children.length > 0
                        spacing: 8
                        Text {
                            Layout.fillWidth: badgeHolder.children.length === 0
                            visible: dialog.subtitle.length > 0
                            text: dialog.subtitle
                            elide: Text.ElideRight
                            font.pixelSize: 13
                            color: Theme.surfaceTextDim
                        }
                        Row { id: badgeHolder }
                        Item { Layout.fillWidth: badgeHolder.children.length > 0 }
                    }
                }
                Row {
                    id: actionHolder
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: -6
                    visible: children.length > 0
                    spacing: 4
                }
                ToolButton {
                    visible: dialog.closable
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: -6
                    Layout.rightMargin: -10
                    text: "✕"
                    palette.buttonText: Theme.surfaceText
                    font.pixelSize: 16
                    onClicked: dialog.close()
                    Accessible.name: qsTr("Close")
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: 12
            Layout.bottomMargin: 14
            visible: dialog.title.length > 0
            height: 2
            color: dialog.accent
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10
        }
    }
}
