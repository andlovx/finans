import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// A decision the game waits for: buying or selling a ticket, which way to
// move, bail, a bond on square 60 in good times, ... The engine describes the
// choice; this popup only shows it to the player at this computer it belongs to.
Popup {
    id: popup
    readonly property var c: GameController.choice
    readonly property var p: c.player !== undefined ? (GameController.players[c.player] || ({})) : ({})
    readonly property var options: c.options || []

    visible: c.kind !== undefined

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(460, parent ? parent.width - 40 : 460)
    modal: true
    dim: true
    Overlay.modal: Shade {}
    padding: 16
    closePolicy: Popup.NoAutoClose

    background: Rectangle {
        radius: 10
        color: Theme.surface
        border.color: popup.p.color || Theme.surfaceBorder
        border.width: 3
    }

    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            spacing: 10
            Image {
                source: popup.p.marker ? GameController.markerSource(popup.p.marker) : ""
                sourceSize: Qt.size(70, 40)
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    Layout.fillWidth: true
                    text: popup.c.title || ""
                    wrapMode: Text.WordWrap
                    font.pixelSize: 19
                    font.bold: true
                    color: Theme.surfaceText
                }
                Text {
                    Layout.fillWidth: true
                    text: popup.p.name || ""
                    font.pixelSize: 13
                    color: Theme.surfaceTextDim
                }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: text.length > 0
            wrapMode: Text.WordWrap
            text: popup.c.text || ""
            font.pixelSize: 14
            color: Theme.surfaceText
        }
        // Many short options (1–10 steps) in a grid, few long ones in a column.
        GridLayout {
            Layout.fillWidth: true
            columns: popup.options.length > 4 ? 5 : 1
            rowSpacing: 6
            columnSpacing: 6
            Repeater {
                model: popup.options
                FinansButton {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    text: modelData.label
                    // The first option is the one that does something.
                    tint: index === 0 || popup.options.length > 4 ? Theme.arrowGreen : "#56606f"
                    onClicked: GameController.choose(modelData.id)
                }
            }
        }
    }
}
