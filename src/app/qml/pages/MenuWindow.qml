// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The start window: the main menu card and the start pages (new game, join,
// lobby), alone in a window with no frame and nothing around them. Each page
// slides in over the one before. Shown while there is no game; the game
// window (Main.qml) is hidden meanwhile. Drag a card's empty parts to move
// it. The rules open in a window of their own.
FinansWindow {
    id: menu

    // Room around the cards for their shadows; the pages keep 20 more.
    readonly property real margin: 24
    // The menu card's height, which follows the language.
    property real menuHeight: 672
    // As big as the biggest card: the new game page, or the menu.
    readonly property size area: Qt.size(720 + 2 * margin, Math.max(640, menuHeight + 40) + 2 * margin)
    // On Android the window fills the screen, the table round the cards;
    // elsewhere it is as big as the cards.
    readonly property bool fillsScreen: Qt.platform.os === "android"
    // Never bigger than the screen, or on Android the window: everything
    // shrinks to fit. On a phone nothing shrinks: the pages fill the screen.
    readonly property real fit: Theme.phone ? 1
                              : fillsScreen ? Math.min(1, width / area.width, height / area.height)
                                            : Math.min(1, (Screen.desktopAvailableHeight - 40) / area.height)

    // In the middle of the screen it is on.
    function centre() {
        x = Screen.virtualX + (Screen.width - width) / 2
        y = Screen.virtualY + (Screen.height - height) / 2
    }

    // Shown by the game window, never with it.
    transientParent: null
    flags: Qt.Window | Qt.FramelessWindowHint
    color: fillsScreen ? Theme.table : "transparent"
    background: null
    title: "Finans"
    width: fillsScreen ? Screen.desktopAvailableWidth : Math.ceil(area.width * fit)
    height: fillsScreen ? Screen.desktopAvailableHeight : Math.ceil(area.height * fit)
    onClosing: Qt.quit()
    // Android's Back goes back a page, or does what the page's back()
    // does (the lobby leaves the game); from the menu it leaves the app.
    Shortcut {
        sequence: "Back"
        enabled: stack.depth > 1
        onActivated: {
            if (typeof stack.currentItem.back === "function")
                stack.currentItem.back()
            else
                stack.pop()
        }
    }
    // Back at the menu for next time, once the game has started.
    onVisibleChanged: if (!visible) stack.pop(null, StackView.Immediate)

    Shortcut { sequence: "F1"; onActivated: menu.toggleRules() }

    // The rules: in a window of their own, too big for this one; on Android,
    // which has no room for a second window, over the menu as in a game.
    RulesWindow { id: rulesWindow }
    RulesPopup { id: rulesPopup }
    function toggleRules() {
        if (fillsScreen)
            rulesPopup.toggle()
        else
            rulesWindow.toggle()
    }

    Item {
        anchors.centerIn: parent
        width: Theme.phone ? menu.width : menu.area.width
        height: Theme.phone ? menu.height : menu.area.height
        scale: menu.fit
        // Esc quits from the menu, unless something inside (the language
        // list) uses it.
        focus: true
        Keys.onEscapePressed: if (stack.depth === 1) Qt.quit()

        // Drag what is not a control to move the window: it has no title bar.
        // Not on Android, where it fills the screen (and the menu may scroll).
        DragHandler {
            enabled: !menu.fillsScreen
            target: null
            onActiveChanged: if (active) menu.startSystemMove()
        }

        AboutPopup { id: aboutPopup }

        StackView {
            id: stack
            anchors.fill: parent
            initialItem: menuPage

            // The next page slides in from the right, over the one before.
            readonly property int slide: 300
            pushEnter: Transition {
                XAnimator { from: stack.width; to: 0; duration: stack.slide; easing.type: Easing.OutCubic }
            }
            pushExit: Transition {
                XAnimator { from: 0; to: -stack.width; duration: stack.slide; easing.type: Easing.OutCubic }
            }
            popEnter: Transition {
                XAnimator { from: -stack.width; to: 0; duration: stack.slide; easing.type: Easing.OutCubic }
            }
            popExit: Transition {
                XAnimator { from: 0; to: stack.width; duration: stack.slide; easing.type: Easing.OutCubic }
            }
        }
    }

    Component {
        id: menuPage
        Item {
            // Striped border reminiscent of the box cover, sized to what it
            // holds; on a phone the whole screen, the content scrolling if
            // it is too tall.
            DialogBackground {
                id: card
                // The stripes and the space between them and the content.
                readonly property real band: Theme.phone ? 44 : 52
                readonly property real contentHeight: column.implicitHeight + 2 * band
                anchors.centerIn: parent
                width: Theme.phone ? parent.width : 560
                height: Theme.phone ? parent.height : contentHeight
                onContentHeightChanged: menu.menuHeight = contentHeight
                Component.onCompleted: menu.menuHeight = contentHeight
                opaque: true // nothing of the desktop shows through
                radius: Theme.phone ? 0 : 10
                border.width: Theme.phone ? 0 : 1
                CardShadow { visible: !Theme.phone }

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

        Flickable {
            anchors.fill: parent
            anchors.topMargin: card.band - 8
            anchors.bottomMargin: card.band - 8
            contentWidth: width
            contentHeight: Math.max(height, column.implicitHeight + 16)
            interactive: contentHeight > height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            anchors.centerIn: parent
            width: Theme.phone ? Math.min(parent.width - 64, 400) : card.width * 0.7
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
                onClicked: stack.push(Qt.resolvedUrl("NewGamePage.qml"), { lan: false })
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Saved games")
                onClicked: stack.push(Qt.resolvedUrl("SavedGamesPage.qml"))
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Host LAN game")
                tint: Theme.dividendBlue
                onClicked: stack.push(Qt.resolvedUrl("NewGamePage.qml"), { lan: true })
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Join LAN game")
                tint: Theme.dividendBlue
                onClicked: stack.push(Qt.resolvedUrl("JoinGamePage.qml"))
            }
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 10
                spacing: 8
                Text { text: qsTr("Language:"); color: Theme.surfaceText; font.pixelSize: 15 }
                FinansComboBox {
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
                onClicked: menu.toggleRules()
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Quit")
                tint: Theme.buttonNeutral
                onClicked: Qt.quit()
            }
            // The version, in the corner: it opens the About dialog.
            Text {
                Layout.alignment: Qt.AlignRight
                text: qsTr("Version %1").arg(Qt.application.version)
                color: versionHover.hovered ? Theme.surfaceText : Theme.surfaceTextDim
                font.pixelSize: 13
                font.underline: versionHover.hovered
                HoverHandler { id: versionHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: aboutPopup.open() }
            }
        }
        }
            }
        }
    }
}
