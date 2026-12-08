import QtQuick
import QtQuick.Controls
import Finans

// A yes/no question over a darkened window. The buttons carry our own
// translations: Qt has none in Swedish for its standard buttons.
Dialog {
    anchors.centerIn: parent
    modal: true
    Overlay.modal: Shade {}
    footer: DialogButtonBox {
        Button {
            text: qsTr("Yes")
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: qsTr("No")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
