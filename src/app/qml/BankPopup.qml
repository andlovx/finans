import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Rule a: on the bank squares (44–60 and 30) a player may buy any unowned
// plot, traffic or amusement place and any share, before throwing. Opened from
// the side panel; closes itself when there is nothing more to buy.
Popup {
    id: popup

    readonly property var plots: GameController.purchases.filter(o => o.kind === "plot")
    readonly property var shares: GameController.purchases.filter(o => o.kind === "stock")
    readonly property var me: GameController.players[GameController.currentPlayerId] || ({})

    Connections {
        target: GameController
        enabled: popup.visible
        function onStateChanged() {
            if (GameController.purchases.length === 0)
                popup.close()
        }
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(520, parent ? parent.width - 40 : 520)
    height: Math.min(implicitHeight, parent ? parent.height - 60 : 700)
    modal: true
    dim: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        radius: 10
        color: Theme.surface
        border.color: Theme.surfaceBorder
        border.width: 3
    }

    contentItem: ColumnLayout {
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            Layout.leftMargin: 16
            Layout.rightMargin: 6
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Buy from the bank")
                    color: Theme.surfaceText
                    font.pixelSize: 19
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Cash: %1").arg(GameController.formatMoney(popup.me.cash || 0))
                    color: Theme.surfaceTextDim
                    font.pixelSize: 13
                }
            }
            ToolButton {
                text: "✕"
                palette.buttonText: Theme.surfaceText
                font.pixelSize: 16
                onClicked: popup.close()
                Accessible.name: qsTr("Close")
            }
        }
        Rectangle { Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; height: 1; color: Theme.surfaceBorder }

        ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: list.implicitHeight + 24
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                id: list
                width: scroll.availableWidth - 32
                x: 16
                y: 8
                spacing: 4

                Heading { text: qsTr("Plots and places"); visible: popup.plots.length > 0 }
                Repeater {
                    model: popup.plots
                    OfferRow {
                        required property var modelData
                        number: modelData.square
                        name: modelData.name
                        detail: modelData.detail || ""
                        price: modelData.price
                        affordable: modelData.affordable
                        onBuy: GameController.buyProperty(modelData.square)
                    }
                }
                Heading { text: qsTr("Shares"); visible: popup.shares.length > 0 }
                Repeater {
                    model: popup.shares
                    OfferRow {
                        required property var modelData
                        name: modelData.name
                        detail: modelData.detail || ""
                        price: modelData.price
                        affordable: modelData.affordable
                        onBuy: GameController.buyStock(modelData.stock)
                    }
                }
            }
        }
    }

    component Heading: Text {
        Layout.topMargin: 8
        font.pixelSize: 13
        font.bold: true
        color: Theme.surfaceTextDim
    }

    component OfferRow: RowLayout {
        id: row
        property int number: 0
        property string name
        property string detail
        property double price
        property bool affordable
        signal buy()
        Layout.fillWidth: true
        spacing: 8
        Text {
            Layout.preferredWidth: 22
            horizontalAlignment: Text.AlignRight
            text: row.number > 0 ? row.number : ""
            font.pixelSize: 13
            font.bold: true
            color: Theme.surfaceTextDim
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { Layout.fillWidth: true; text: row.name; elide: Text.ElideRight; font.pixelSize: 14; font.bold: true; color: Theme.surfaceText }
            Text { Layout.fillWidth: true; visible: row.detail.length > 0; text: row.detail; elide: Text.ElideRight; font.pixelSize: 12; color: Theme.surfaceTextDim }
        }
        Text {
            text: GameController.formatMoney(row.price)
            font.pixelSize: 14
            font.bold: true
            color: row.affordable ? Theme.surfaceText : Theme.surfaceTextDim
        }
        FinansButton {
            text: qsTr("Buy")
            font.pixelSize: 13
            padding: 6
            tint: Theme.arrowGreen
            disabledColor: Theme.surfaceRaised
            disabledTextColor: Theme.surfaceTextDim
            enabled: row.affordable
            onClicked: row.buy()
            background.implicitWidth: 64
            background.implicitHeight: 30
        }
    }
}
