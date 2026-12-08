import QtQuick
import Finans

// Take a card: bold capitals.
BoardPrint {
    box: Qt.rect(face.pad, face.pad, face.width - 2 * face.pad, face.height - 2 * face.pad)
    text: face.print(face.sq.name.toUpperCase())
    font.weight: Font.Bold
    size: 12
}
