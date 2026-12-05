import QtQuick
import QtQuick.Controls
import Finans

Button {
    id: control
    property color tint: Theme.accent
    font.pixelSize: 16
    font.bold: true
    padding: 12
    contentItem: Text {
        text: control.text
        font: control.font
        color: control.enabled ? "#fff8ec" : "#d8cbb5"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        implicitWidth: 120
        implicitHeight: 40
        radius: 6
        color: !control.enabled ? "#9b8f7d" : control.down ? Qt.darker(control.tint, 1.25)
             : control.hovered ? Qt.lighter(control.tint, 1.1) : control.tint
        border.color: Qt.darker(control.tint, 1.6)
        border.width: 1
    }
}
