// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The bottom of the side panel: chat with the other players, or the game's
// events, on two tabs. Chat is shown unless the events were chosen last time.
// A message goes to everyone, or to the players picked under the messages.
ColumnLayout {
    id: messages
    spacing: 6

    Settings {
        id: settings
        category: "panel"
        property string tab: "chat"
    }
    readonly property bool chatShown: settings.tab !== "events"

    // Messages that came while the events were shown.
    property int unread: 0
    property int seen: GameController.chat.length
    Connections {
        target: GameController
        function onChatChanged() {
            const n = GameController.chat.length
            if (n === 0) {
                messages.unread = 0
            } else if (messages.chatShown) {
                messages.unread = 0
            } else if (n > messages.seen && !GameController.chat[n - 1].own) {
                messages.unread += n - messages.seen
            }
            messages.seen = n
        }
    }

    // Players a message can be sent to: the people at the table, not the
    // computer and not the sender.
    readonly property var others: GameController.players.filter(p => !p.ai && p.id !== GameController.chatSender)
    property var recipients: [] // player ids; empty means everyone
    onOthersChanged: recipients = recipients.filter(id => others.some(p => p.id === id))

    function toggle(id) {
        recipients = recipients.includes(id) ? recipients.filter(x => x !== id) : recipients.concat([id])
        // Everyone picked one by one is the same as everyone.
        if (recipients.length === others.length)
            recipients = []
    }
    function names(ids) {
        return ids.map(id => (GameController.players[id] || {}).name || "?").join(", ")
    }
    function send() {
        if (input.text.trim().length === 0)
            return
        GameController.sendChat(input.text, recipients)
        input.clear()
    }

    // Tabs
    RowLayout {
        Layout.fillWidth: true
        spacing: 14
        PanelTab {
            text: qsTr("Chat")
            badge: messages.unread
            current: messages.chatShown
            onClicked: { settings.tab = "chat"; messages.unread = 0 }
        }
        PanelTab {
            text: qsTr("Events")
            current: !messages.chatShown
            onClicked: { settings.tab = "events"; messages.unread = 0 }
        }
        Item { Layout.fillWidth: true }
    }

    // Chat
    ListView {
        id: chatList
        visible: messages.chatShown
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 6
        model: GameController.chat
        onCountChanged: Qt.callLater(positionViewAtEnd)
        onVisibleChanged: if (visible) Qt.callLater(positionViewAtEnd)
        delegate: Column {
            id: line
            required property var modelData
            width: ListView.view.width
            spacing: 1
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: line.modelData.to.length === 0 ? line.modelData.fromName
                      : qsTr("%1 to %2").arg(line.modelData.fromName).arg(line.modelData.toNames)
                font.pixelSize: 11
                font.bold: true
                font.italic: line.modelData.to.length > 0
                color: line.modelData.color ? Qt.lighter(line.modelData.color, 1.5) : Theme.surfaceTextDim
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: line.modelData.text
                font.pixelSize: 13
                color: Theme.surfaceText
            }
        }
        Text {
            anchors.centerIn: parent
            width: parent.width
            visible: chatList.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: messages.others.length > 0 ? qsTr("No messages yet") : qsTr("Nobody else at the table to chat with")
            font.pixelSize: 12
            color: Theme.surfaceTextDim
        }
    }

    // Who the message goes to
    Flow {
        visible: messages.chatShown && messages.others.length > 0
        Layout.fillWidth: true
        spacing: 4
        Chip {
            text: qsTr("All")
            selected: messages.recipients.length === 0
            onClicked: messages.recipients = []
        }
        Repeater {
            model: messages.others
            Chip {
                required property var modelData
                text: modelData.name
                tint: modelData.color
                selected: messages.recipients.includes(modelData.id)
                onClicked: messages.toggle(modelData.id)
            }
        }
    }

    RowLayout {
        visible: messages.chatShown
        Layout.fillWidth: true
        spacing: 6
        TextField {
            id: input
            Layout.fillWidth: true
            maximumLength: 500
            placeholderText: messages.recipients.length === 0 ? qsTr("Message to everyone")
                                                              : qsTr("Message to %1").arg(messages.names(messages.recipients))
            font.pixelSize: 13
            color: Theme.surfaceText
            placeholderTextColor: Theme.surfaceTextDim
            background: Rectangle {
                implicitHeight: 32
                radius: 6
                color: Theme.surfaceRaised
                border.color: input.activeFocus ? Theme.accent : Theme.surfaceBorder
            }
            onAccepted: messages.send()
            // Esc gives the keys back to the board (view shortcuts, Space to roll).
            Keys.onEscapePressed: focus = false
        }
        Button {
            text: qsTr("Send")
            enabled: input.text.trim().length > 0
            onClicked: messages.send()
            font.pixelSize: 13
            contentItem: Text {
                text: parent.text
                font: parent.font
                color: parent.enabled ? Theme.surfaceText : Theme.surfaceTextDim
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                implicitWidth: 64
                implicitHeight: 32
                radius: 6
                color: parent.hovered && parent.enabled ? Theme.surfaceHover : Theme.surfaceRaised
                border.color: Theme.surfaceBorder
            }
        }
    }

    // Events
    ListView {
        visible: !messages.chatShown
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: GameController.log
        spacing: 2
        delegate: Text {
            required property string modelData
            required property int index
            width: ListView.view.width
            wrapMode: Text.WordWrap
            text: modelData
            font.pixelSize: 12
            color: index === 0 ? Theme.surfaceText : Theme.surfaceTextDim
        }
    }
}
