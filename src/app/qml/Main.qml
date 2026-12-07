import QtCore
import QtQuick
import QtQuick.Controls
import Finans

ApplicationWindow {
    id: window
    width: 1400
    height: 900
    minimumWidth: 900
    minimumHeight: 600
    visible: true
    title: "Finans"
    color: Theme.table

    // Full screen: F11, --fullscreen or the game menu. Leaving restores the
    // window as it was before (normal or maximized).
    readonly property bool fullScreen: visibility === Window.FullScreen
    property int restoreVisibility: Window.Windowed
    function setFullScreen(on) {
        if (on === fullScreen)
            return
        if (on) {
            restoreVisibility = visibility === Window.Maximized ? Window.Maximized : Window.Windowed
            showFullScreen()
        } else {
            visibility = restoreVisibility
        }
    }
    function toggleFullScreen() { setFullScreen(!fullScreen) }

    // Full screen is kept for the next start (not for screenshot runs).
    readonly property bool remember: !Qt.application.arguments.some(a => a.startsWith("--screenshot"))
    Settings {
        id: windowSettings
        category: "window"
        property bool fullScreen: false
    }
    // Nothing is saved until the setting has been applied: the window shows
    // itself (windowed) before that.
    property bool restored: false
    Component.onCompleted: {
        if (remember && windowSettings.fullScreen)
            setFullScreen(true)
        restored = true
    }
    // Closing hides the window first; that is not leaving full screen.
    onVisibilityChanged: {
        if (remember && restored && visibility !== Window.Hidden && visibility !== Window.Minimized)
            windowSettings.fullScreen = fullScreen
    }

    Shortcut { sequence: "F11"; onActivated: window.toggleFullScreen() }

    // The rule sheet: F1, the main menu or the game menu.
    RulesPopup { id: rulesPopup }
    function toggleRules() { rulesPopup.toggle() }
    Shortcut { sequence: "F1"; onActivated: window.toggleRules() }

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: MainMenu {}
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
