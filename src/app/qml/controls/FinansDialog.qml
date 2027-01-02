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
//
// It fades in as it opens and out as it closes. New content fades in over
// the old (`swap`).
//
// Never taller than the window (a phone held sideways): the content below
// the header scrolls when it does not fit. On Android Back closes one that
// can be closed.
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
    // Open or opening, not closing: `visible` stays true while it fades out.
    property bool showing: false
    onAboutToShow: showing = true
    onAboutToHide: showing = false
    property alias badge: badgeHolder.data // shown after the subtitle
    property alias actions: actionHolder.data // buttons before the close button
    default property alias content: body.data

    signal dragged()

    parent: Overlay.overlay
    anchors.centerIn: centred ? parent : undefined
    // A corner panel over the board (a square's facts) keeps clear of the
    // status bar below it (the board's bottomInset) too.
    height: parent ? Math.min(implicitHeight, parent.height - (centred ? 20 : (parent.bottomInset || 0) + 32))
                   : implicitHeight
    modal: true
    dim: modal
    // On Android one that can be closed takes the keys, so that Back closes
    // it: otherwise no one has it (a popup that closes on Esc keeps it from
    // the game's shortcuts) and the app goes to the background.
    focus: closable && Qt.platform.os === "android"
    Overlay.modal: Shade {}
    padding: Theme.dialogPadding
    topPadding: Theme.dialogPadding - 4

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 150; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 120; easing.type: Easing.InCubic }
    }

    // Change what the dialog shows, the new content fading in over the old
    // (a picture of it, behind, kept where it was while the dialog takes its
    // new size) as that fades out.
    function swap(change) {
        if (!visible || crossFade.running) {
            change()
            return
        }
        const item = contentItem
        item.grabToImage(result => {
            previous.source = result.url
            previous.wasX = x
            previous.wasY = y
            change()
            crossFade.restart()
        }, Qt.size(item.width * Screen.devicePixelRatio, item.height * Screen.devicePixelRatio))
    }
    ParallelAnimation {
        id: crossFade
        NumberAnimation { target: dialog.contentItem; property: "opacity"; from: 0; to: 1; duration: 220; easing.type: Easing.InOutQuad }
        NumberAnimation { target: previous; property: "opacity"; from: 1; to: 0; duration: 220; easing.type: Easing.InOutQuad }
        onFinished: previous.source = ""
    }

    background: DialogBackground {
        accent: dialog.accentFrame ? dialog.accent : Theme.surfaceBorder
        opaque: dialog.opaque
        // The content as it was, fading out under the new (swap), where it
        // was on screen; cut to where the content is now.
        Item {
            x: dialog.leftPadding
            y: dialog.topPadding
            width: dialog.availableWidth
            height: dialog.availableHeight
            clip: true
            Image {
                id: previous
                property real wasX: 0
                property real wasY: 0
                x: wasX - dialog.x
                y: wasY - dialog.y
                width: sourceSize.width / Screen.devicePixelRatio
                height: sourceSize.height / Screen.devicePixelRatio
                opacity: 0
                visible: source.toString().length > 0
            }
        }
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
                // The buttons reach up over the padding; on a phone, where they
                // are large, into the dialog's corner.
                readonly property real buttonTop: Theme.phone ? -dialog.topPadding : -6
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
                    Layout.topMargin: header.buttonTop
                    visible: children.length > 0
                    spacing: 4
                }
                CloseButton {
                    visible: dialog.closable
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: header.buttonTop
                    Layout.rightMargin: Theme.phone ? -dialog.rightPadding : -10
                    onClicked: dialog.close()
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

        // The content, scrolling when the window is too low for it. A
        // dialog of a set height gives the content what is left.
        Flickable {
            id: scroller
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitWidth: body.implicitWidth
            implicitHeight: body.implicitHeight
            contentWidth: width
            contentHeight: body.height
            interactive: body.implicitHeight > height + 1
            clip: interactive
            boundsBehavior: Flickable.StopAtBounds
            ScrollIndicator.vertical: ScrollIndicator {}

            ColumnLayout {
                id: body
                width: scroller.width
                height: Math.max(implicitHeight, scroller.height)
                spacing: 10
            }
        }
    }
}
