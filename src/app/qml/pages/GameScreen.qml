import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

Page {
    id: screen
    background: Rectangle { color: Theme.table }

    // The view mode and tilt last chosen, kept for the next start. Not for
    // screenshot runs: those always start from the defaults.
    readonly property bool remember: !Qt.application.arguments.some(a => a.startsWith("--screenshot"))
    Settings {
        id: viewSettings
        category: "view"
        property string mode: "overview"
        property bool tilt: false
    }
    Component.onCompleted: {
        if (!remember)
            return
        if (["overview", "follow", "director", "free", "fill"].includes(viewSettings.mode))
            boardView.setMode(viewSettings.mode)
        boardView.tiltWanted = viewSettings.tilt
    }
    Connections {
        target: boardView
        enabled: screen.remember
        function onModeChanged() { viewSettings.mode = boardView.mode }
        function onTiltWantedChanged() { viewSettings.tilt = boardView.tiltWanted }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        BoardView {
            id: boardView
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Menu button: view mode, tilt, language, leave and quit.
            ToolButton {
                id: menuButton
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: 10
                width: 40
                height: 40
                down: gameMenu.visible
                ToolTip.visible: hovered && !gameMenu.visible
                ToolTip.text: qsTr("Menu")
                Accessible.name: qsTr("Menu")
                background: Rectangle {
                    radius: 6
                    color: Theme.surface
                    border.color: Theme.surfaceBorder
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: menuButton.down ? Theme.surfaceSelected : menuButton.hovered ? Theme.surfaceHover : "transparent"
                    }
                }
                contentItem: Item {
                    Column {
                        anchors.centerIn: parent
                        spacing: 4
                        Repeater {
                            model: 3
                            Rectangle { width: 18; height: 2; radius: 1; color: Theme.surfaceText }
                        }
                    }
                }
                onClicked: gameMenu.visible ? gameMenu.close() : gameMenu.open()

                Menu {
                    id: gameMenu
                    y: menuButton.height + 4
                    palette.window: Theme.surface
                    palette.windowText: Theme.surfaceText
                    palette.text: Theme.surfaceText
                    palette.highlight: Theme.surfaceSelected
                    palette.highlightedText: Theme.surfaceText
                    palette.base: Theme.surfaceRaised
                    palette.button: Theme.surfaceRaised
                    palette.buttonText: Theme.surfaceText
                    palette.mid: Theme.surfaceBorder
                    palette.dark: Theme.surfaceBorder
                    palette.light: Theme.surfaceBorder
                    background: Rectangle {
                        implicitWidth: 220
                        radius: 8
                        color: Theme.surface
                        border.color: Theme.surfaceBorder
                    }

                    SectionLabel { text: qsTr("View") }
                    // Items are written out: a Repeater inside a Menu re-creates its
                    // items in the wrong place when the language changes.
                    ViewMenuItem { mode: "overview"; text: qsTr("Overview"); key: "1" }
                    ViewMenuItem { mode: "follow"; text: qsTr("Follow"); key: "2" }
                    ViewMenuItem { mode: "director"; text: qsTr("Director"); key: "3" }
                    ViewMenuItem { mode: "free"; text: qsTr("Free"); key: "4" }
                    ViewMenuItem { mode: "fill"; text: qsTr("Fill window"); key: "5" }
                    KeyMenuItem {
                        text: qsTr("Tilt")
                        key: "T"
                        checkable: true
                        enabled: !boardView.fill
                        checked: boardView.tilt
                        onTriggered: boardView.tiltWanted = checked
                    }
                    KeyMenuItem {
                        text: qsTr("Full screen")
                        key: "F11"
                        checkable: true
                        checked: screen.ApplicationWindow.window ? screen.ApplicationWindow.window.fullScreen : false
                        onTriggered: screen.ApplicationWindow.window.setFullScreen(checked)
                    }

                    MenuSeparator {}
                    SectionLabel { text: qsTr("Language") }
                    LanguageMenuItem { language: "sv"; text: "Svenska" }
                    LanguageMenuItem { language: "en"; text: "English" }

                    MenuSeparator {}
                    KeyMenuItem {
                        text: qsTr("Rules")
                        key: "F1"
                        onTriggered: screen.ApplicationWindow.window.toggleRules()
                    }
                    KeyMenuItem {
                        text: qsTr("Leave game…")
                        onTriggered: leaveDialog.open()
                    }
                    KeyMenuItem {
                        text: qsTr("Quit")
                        onTriggered: quitDialog.open()
                    }
                }
            }
        }

        SidePanel {
            Layout.preferredWidth: 340
            Layout.fillHeight: true
        }
    }

    ButtonGroup { id: viewGroup }
    ButtonGroup { id: languageGroup }

    // Small heading inside the menu.
    component SectionLabel: Label {
        leftPadding: 12
        topPadding: 6
        bottomPadding: 2
        font.pixelSize: 12
        font.bold: true
        color: Theme.surfaceTextDim
    }

    // Menu entry with its keyboard shortcut shown on the right.
    component KeyMenuItem: MenuItem {
        id: item
        property string key
        // A plain check mark on the chosen item instead of a checkbox on every item.
        indicator: Text {
            x: item.mirrored ? item.width - width - item.rightPadding : item.leftPadding
            y: item.topPadding + (item.availableHeight - height) / 2
            width: 16
            visible: item.checkable
            text: item.checked ? "✓" : ""
            font.pixelSize: item.font.pixelSize
            font.bold: true
            color: Theme.surfaceText
        }
        contentItem: Item {
            implicitWidth: row.implicitWidth + row.anchors.leftMargin
            implicitHeight: row.implicitHeight
            RowLayout {
                id: row
                anchors.fill: parent
                anchors.leftMargin: item.indicator ? item.indicator.width + item.spacing : 0
                spacing: 24
                Label {
                    Layout.fillWidth: true
                    text: item.text
                    font: item.font
                    color: item.highlighted ? item.palette.highlightedText : item.palette.windowText
                }
                Label {
                    visible: item.key !== ""
                    text: item.key
                    font: item.font
                    opacity: 0.6
                    color: item.highlighted ? item.palette.highlightedText : item.palette.windowText
                }
            }
        }
    }

    component ViewMenuItem: KeyMenuItem {
        required property string mode
        checkable: true
        ButtonGroup.group: viewGroup
        checked: boardView.mode === mode
        onTriggered: boardView.setMode(mode)
    }

    component LanguageMenuItem: KeyMenuItem {
        required property string language
        checkable: true
        ButtonGroup.group: languageGroup
        checked: GameController.language === language
        onTriggered: GameController.language = language
    }

    Shortcut { sequence: "1"; onActivated: boardView.setMode("overview") }
    Shortcut { sequence: "2"; onActivated: boardView.setMode("follow") }
    Shortcut { sequence: "3"; onActivated: boardView.setMode("director") }
    Shortcut { sequence: "4"; onActivated: boardView.setMode("free") }
    Shortcut { sequence: "5"; onActivated: boardView.setMode("fill") }
    Shortcut { sequence: "T"; enabled: !boardView.fill; onActivated: boardView.tiltWanted = !boardView.tiltWanted }
    Shortcut { sequence: "+"; onActivated: boardView.zoomBy(1.25, boardView.width / 2, boardView.height / 2) }
    Shortcut { sequence: "-"; onActivated: boardView.zoomBy(0.8, boardView.width / 2, boardView.height / 2) }
    Shortcut { sequence: "Space"; onActivated: if (GameController.localTurn && GameController.phase === "awaitRoll") GameController.rollDice() }

    CardPopup { id: cardPopup }
    Connections {
        target: GameController
        function onCardDrawn(playerId, deck, title, text) {
            const p = GameController.players[playerId]
            cardPopup.showCard(deck, title, text, p ? p.name : "")
        }
    }

    Dialog {
        id: leaveDialog
        anchors.centerIn: parent
        title: qsTr("Leave the game?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: {
            GameController.leaveGame()
            screen.StackView.view.replace(null, Qt.resolvedUrl("MainMenu.qml"))
        }
    }

    Dialog {
        id: quitDialog
        anchors.centerIn: parent
        title: qsTr("Quit Finans?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: Qt.quit()
    }

    Rectangle {
        anchors.centerIn: parent
        visible: GameController.phase === "gameOver"
        width: 420
        height: 160
        radius: 10
        color: Theme.paper
        border.color: Theme.accent
        border.width: 4
        Column {
            anchors.centerIn: parent
            spacing: 12
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("%1 wins!").arg(GameController.players[GameController.winnerId] ? GameController.players[GameController.winnerId].name : "")
                font.pixelSize: 30
                font.bold: true
                color: Theme.accent
            }
            FinansButton {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Back to menu")
                onClicked: {
                    GameController.leaveGame()
                    screen.StackView.view.replace(null, Qt.resolvedUrl("MainMenu.qml"))
                }
            }
        }
    }
}
