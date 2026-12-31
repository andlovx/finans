// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The printed rule sheet, in the current language, to scroll through. Read
// when `shown` turns true, and again when the language changes while shown.
// In the rules popup (over the game) and the rules window (from the menu).
//
// A search row above the text, opened by the magnifying glass (the
// dialog's SearchButton) or Ctrl+F, searches as you type: every match is
// marked and the view follows the current one. Enter or F3 goes to the next,
// with Shift to the one before; Escape closes the search.
FocusScope {
    id: root
    property bool shown: false
    property string rules
    property bool searching: false

    function openSearch() {
        searching = true
        searchField.forceActiveFocus()
        searchField.selectAll()
    }
    function closeSearch() {
        searching = false
        rulesEdit.forceActiveFocus()
    }
    function toggleSearch() {
        if (searching)
            closeSearch()
        else
            openSearch()
    }

    onShownChanged: {
        if (!shown)
            return
        rules = GameController.rulesText(Theme.accent)
        searching = false
        Qt.callLater(() => rulesEdit.forceActiveFocus())
    }
    Connections {
        target: GameController
        enabled: root.shown
        function onLanguageChanged() { root.rules = GameController.rulesText(Theme.accent) }
    }

    // Keys, not Shortcut: the rules text, read only as it is, still takes
    // Ctrl+F from the shortcuts, and passes it on here.
    Keys.onPressed: (event) => {
        if (event.matches(StandardKey.Find)) {
            openSearch()
        } else if (searching && event.matches(StandardKey.FindNext)) {
            search.next()
        } else if (searching && event.matches(StandardKey.FindPrevious)) {
            search.previous()
        } else {
            return
        }
        event.accepted = true
    }

    TextSearch {
        id: search
        document: rulesEdit.textDocument
        query: root.searching ? searchField.text : ""
        matchColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
        currentColor: Theme.accent
        onMatchesChanged: if (current >= 0) root.reveal(currentStart)
    }

    // Scrolls so that the text at `position` is in view, a third down.
    function reveal(position) {
        const flick = scroll.contentItem
        const r = rulesEdit.positionToRectangle(position)
        if (r.y >= flick.contentY && r.y + r.height <= flick.contentY + flick.height)
            return
        const most = Math.max(0, flick.contentHeight - flick.height)
        flick.contentY = Math.max(0, Math.min(most, r.y - flick.height / 3))
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            visible: root.searching
            spacing: 8

            FinansTextField {
                id: searchField
                Layout.fillWidth: true
                placeholderText: qsTr("Search the rules")
                Keys.onReturnPressed: (event) => event.modifiers & Qt.ShiftModifier ? search.previous() : search.next()
                Keys.onEnterPressed: (event) => event.modifiers & Qt.ShiftModifier ? search.previous() : search.next()
                // A second Escape closes the rules.
                Keys.onEscapePressed: root.closeSearch()
            }
            Text {
                visible: searchField.text !== ""
                text: search.count === 0 ? qsTr("No match")
                                         : qsTr("%1 of %2").arg(search.current + 1).arg(search.count)
                color: search.count === 0 ? Theme.surfaceNegative : Theme.surfaceTextDim
                font.pixelSize: 14
            }
            FinansButton {
                Layout.preferredWidth: 44
                text: "▲"
                tint: Theme.buttonNeutral
                enabled: search.count > 0
                focusPolicy: Qt.NoFocus
                onClicked: search.previous()
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Previous match (Shift+Enter)")
            }
            FinansButton {
                Layout.preferredWidth: 44
                text: "▼"
                tint: Theme.buttonNeutral
                enabled: search.count > 0
                focusPolicy: Qt.NoFocus
                onClicked: search.next()
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Next match (Enter)")
            }
        }

        ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true

            TextEdit {
                id: rulesEdit
                width: scroll.availableWidth
                rightPadding: scroll.ScrollBar.vertical.visible ? 14 : 0
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.RichText
                text: root.rules
                color: Theme.surfaceText
                selectionColor: Theme.surfaceSelected
                font.pixelSize: 14
            }
        }
    }
}
