import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Square 46: the bank sells a bond to the highest bidder. Every player bids
// once, without seeing the other bids. Shown in turn for each player at this
// computer who still has to bid.
Popup {
    id: popup
    readonly property int bidder: GameController.localBidder
    readonly property var p: GameController.players[bidder] || ({})
    readonly property double minimum: GameController.auctionMinimum

    visible: bidder >= 0
    onBidderChanged: amountField.text = ""

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(420, parent ? parent.width - 40 : 420)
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
                    text: qsTr("Bond auction")
                    font.pixelSize: 19
                    font.bold: true
                    color: Theme.surfaceText
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("%1, your bid").arg(popup.p.name || "")
                    font.pixelSize: 13
                    color: Theme.surfaceTextDim
                }
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("The bank sells bond no. %1 to the highest bidder. Bids are secret; the lowest bid is %2. You have %3.")
                  .arg(GameController.auctionBondNumber)
                  .arg(GameController.formatMoney(popup.minimum))
                  .arg(GameController.formatMoney(popup.p.cash || 0))
            font.pixelSize: 14
            color: Theme.surfaceText
        }
        TextField {
            id: amountField
            Layout.fillWidth: true
            focus: true
            placeholderText: qsTr("Amount")
            inputMethodHints: Qt.ImhDigitsOnly
            validator: IntValidator { bottom: 1 }
            color: Theme.surfaceText
            placeholderTextColor: Theme.surfaceTextDim
            background: Rectangle { radius: 5; color: Theme.surfaceRaised; border.color: Theme.surfaceBorder }
            onAccepted: if (bidButton.enabled) bidButton.clicked()
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            FinansButton {
                id: bidButton
                Layout.fillWidth: true
                text: qsTr("Bid")
                tint: Theme.arrowGreen
                disabledColor: Theme.surfaceRaised
                disabledTextColor: Theme.surfaceTextDim
                readonly property double amount: Number(amountField.text)
                enabled: amountField.acceptableInput && amount >= popup.minimum && amount <= (popup.p.cash || 0)
                onClicked: GameController.placeBid(popup.bidder, amount)
            }
            FinansButton {
                Layout.fillWidth: true
                text: qsTr("Pass")
                tint: "#56606f"
                onClicked: GameController.placeBid(popup.bidder, 0)
            }
        }
    }
}
