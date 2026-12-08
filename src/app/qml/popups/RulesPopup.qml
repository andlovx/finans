import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// The printed rule sheet, in the current language. Opened from the main
// menu, the game menu or with F1.
Popup {
    id: popup
    property string rules

    function toggle() {
        if (visible) {
            close()
        } else {
            rules = GameController.rulesText()
            open()
        }
    }

    Connections {
        target: GameController
        enabled: popup.visible
        function onLanguageChanged() { popup.rules = GameController.rulesText() }
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(760, parent ? parent.width - 60 : 760)
    height: parent ? parent.height - 60 : 700
    modal: true
    dim: true
    Overlay.modal: Shade {}
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        radius: 10
        // Nearly opaque: this is a lot of text to read.
        color: Qt.rgba(Theme.surface.r, Theme.surface.g, Theme.surface.b, 0.98)
        border.color: Theme.surfaceBorder
    }

    contentItem: ColumnLayout {
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            Layout.leftMargin: 20
            Layout.rightMargin: 8
            Text {
                Layout.fillWidth: true
                text: qsTr("Rules")
                color: Theme.surfaceText
                font.pixelSize: 19
                font.bold: true
            }
            ToolButton {
                text: "✕"
                palette.buttonText: Theme.surfaceText
                font.pixelSize: 16
                onClicked: popup.close()
                Accessible.name: qsTr("Close")
            }
        }
        Rectangle { Layout.fillWidth: true; Layout.leftMargin: 20; Layout.rightMargin: 20; height: 1; color: Theme.surfaceBorder }

        ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true

            TextEdit {
                width: scroll.availableWidth
                leftPadding: 24
                rightPadding: 24
                topPadding: 12
                bottomPadding: 24
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.RichText
                text: popup.rules
                color: Theme.surfaceText
                selectionColor: Theme.surfaceSelected
                font.pixelSize: 14
            }
        }
    }
}
