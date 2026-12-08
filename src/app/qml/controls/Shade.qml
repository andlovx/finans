import QtQuick
import Finans

// The darkening behind a popup, faded in and out with ease-in/ease-out.
// Used over the board (BoardView.dimmed) and, for modal popups, over the
// whole window as their Overlay.modal: Qt fades that one by its opacity too.
Rectangle {
    color: Qt.rgba(0, 0, 0, 0.45)
    Behavior on opacity { NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
}
