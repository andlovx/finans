// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The price. (Entrance money waiting on a place is shown beside it, in
// BoardSurface.)
Item {
    id: root
    required property Item face // the SquareFace

    property rect box
    x: box.x; y: box.y; width: box.width; height: box.height
    BoardPrint {
        face: root.face
        box: Qt.rect(0, 0, parent.width, parent.height)
        visible: face.sq.price > 0
        text: face.printText(GameController.formatMoney(face.sq.price))
        size: 10
    }
}
