import QtQuick
import Finans

// Any other square: its name.
BoardPrint {
    box: Qt.rect(0, 0, face.width, face.height)
    text: face.print(face.sq.name)
}
