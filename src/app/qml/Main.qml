// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtCore
import QtQuick
import QtQuick.Controls
import Finans

// The game window. Hidden while there is no game: the start window
// (pages/MenuWindow.qml), with the menu and the start pages, shows instead.
FinansWindow {
    id: window
    width: 1400
    height: 900
    minimumWidth: 900
    minimumHeight: 600
    title: "Finans"
    color: Theme.table

    readonly property bool atMenu: !GameController.inGame
    // Not while the window is still being built: Component.onCompleted
    // shows the first one.
    onAtMenuChanged: if (restored) showWindows()
    // On a phone the game is played sideways: too narrow for the board and
    // the panel upright. The menu and the start pages turn freely.
    Binding {
        target: ScreenOrientation
        property: "landscape"
        value: Theme.phone && !window.atMenu
    }
    // Shows the start window or this one, whichever is due. The one going
    // is hidden first: two windows of one title at once, and the window
    // manager tells them apart as "Finans <2>".
    function showWindows() {
        if (atMenu) {
            if (visible)
                hide()
            if (!menuWindow.visible) {
                menuWindow.centre()
                if (menuWindow.fillsScreen)
                    menuWindow.showMaximized()
                else
                    menuWindow.show()
                menuWindow.requestActivate()
            }
        } else {
            menuWindow.hide()
            visibility = shownVisibility
            requestActivate()
        }
    }
    MenuWindow {
        id: menuWindow
        objectName: "menuWindow" // what screenshots take at the menu
    }

    // How the window is when shown: normal, maximized or full screen. Kept
    // while it is hidden for the menu. On Android it fills the screen, whose
    // size it cannot choose.
    property int shownVisibility: Qt.platform.os === "android" ? Window.Maximized : Window.Windowed
    onVisibilityChanged: (shown) => {
        if (shown === Window.Windowed || shown === Window.Maximized || shown === Window.FullScreen)
            shownVisibility = shown
    }

    // Full screen: F11, --fullscreen or the game menu. Leaving restores the
    // window as it was before (normal or maximized).
    readonly property bool fullScreen: shownVisibility === Window.FullScreen
    property int restoreVisibility: Qt.platform.os === "android" ? Window.Maximized : Window.Windowed
    function setFullScreen(on) {
        // Kept as chosen (F11, the menu, --fullscreen), not as the window
        // happens to be: closing a full screen window, the window manager
        // may first take it out of full screen.
        if (remember && restored)
            windowSettings.fullScreen = on
        if (on === fullScreen)
            return
        if (on)
            restoreVisibility = shownVisibility === Window.Maximized ? Window.Maximized : Window.Windowed
        shownVisibility = on ? Window.FullScreen : restoreVisibility
        // At the menu it takes effect when the window is next shown.
        if (!atMenu)
            visibility = shownVisibility
    }
    function toggleFullScreen() { setFullScreen(!fullScreen) }

    // Full screen is kept for the next start (not for screenshot runs). A
    // phone starts in it: the game then hides Android's status and
    // navigation bars, which the menu keeps.
    readonly property bool remember: !Qt.application.arguments.some(a => a.startsWith("--screenshot"))
    Settings {
        id: windowSettings
        category: "window"
        property bool fullScreen: Theme.phone
    }
    // Nothing is saved until the setting has been applied.
    property bool restored: false
    Component.onCompleted: {
        if (remember && windowSettings.fullScreen)
            setFullScreen(true)
        restored = true
        // Later, so that a game started at once (--demo) skips the menu.
        Qt.callLater(showWindows)
    }

    Shortcut { sequence: "F11"; onActivated: window.toggleFullScreen() }

    // The rule sheet over the game: F1 or the game menu.
    RulesPopup { id: rulesPopup }
    function toggleRules() { rulesPopup.toggle() }
    Shortcut { sequence: "F1"; onActivated: window.toggleRules() }

    // Quitting during a game asks first: from the game menu, and when the
    // window is closed.
    property bool quitConfirmed: false
    function askQuit() { quitDialog.open() }
    onClosing: (close) => {
        if (GameController.inGame && !quitConfirmed) {
            close.accepted = false
            askQuit()
        }
    }
    ConfirmDialog {
        id: quitDialog
        title: qsTr("Quit Finans?")
        // The game waits meanwhile.
        onOpened: GameController.setPaused(true)
        onClosed: GameController.setPaused(false)
        onAccepted: {
            window.quitConfirmed = true
            Qt.quit()
        }
    }

    StackView {
        id: stack
        anchors.fill: parent
    }

    Component {
        id: gameScreen
        GameScreen {}
    }

    Connections {
        target: GameController
        function onInGameChanged() {
            if (GameController.inGame)
                stack.replace(null, gameScreen)
            else // later: this may come from a button of the game screen
                Qt.callLater(stack.clear)
        }
        function onNotify(text) {
            toast.show(text)
        }
    }

    // Small transient message at the bottom of the window.
    Rectangle {
        id: toast
        property alias text: toastText.text
        function show(t) { text = t; opacity = 1; toastTimer.restart() }
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        width: toastText.implicitWidth + 32
        height: toastText.implicitHeight + 16
        radius: 8
        color: "#e6222222"
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 250 } }
        Text { id: toastText; anchors.centerIn: parent; color: "white"; font.pixelSize: 15 }
        Timer { id: toastTimer; interval: 3500; onTriggered: toast.opacity = 0 }
    }
}
