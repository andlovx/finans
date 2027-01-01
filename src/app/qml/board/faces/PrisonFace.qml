// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The prison: a barred window in a brick wall, the text on the bricks.
Item {
    id: root
    required property Item face // the SquareFace: the square and its helpers

    width: face.width
    height: face.height
    clip: true
    Image {
        anchors.fill: parent
        source: face.sq.picture
        fillMode: Image.PreserveAspectCrop
        verticalAlignment: Image.AlignTop
        sourceSize: Qt.size(Math.ceil(face.width * 5), Math.ceil(face.width * 5))
        smooth: true
        mipmap: Theme.pictureMipmaps
        asynchronous: true
    }
    BoardPrint {
        face: root.face
        box: face.part(0.48, 1)
        text: face.printText(face.sq.name.replace(" – ", "\n"))
        font.weight: Font.Bold
        color: Theme.ink
    }
}
