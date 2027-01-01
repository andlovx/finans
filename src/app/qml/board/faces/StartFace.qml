// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Start: the walking couple, and big letters over them.
Item {
    id: root
    required property Item face // the SquareFace: the square and its helpers
    width: face.width
    height: face.height
    clip: true
    Image {
        visible: !!face.sq.picture
        anchors.fill: parent
        source: face.sq.picture || ""
        fillMode: Image.PreserveAspectCrop
        verticalAlignment: Image.AlignBottom
        horizontalAlignment: Image.AlignHCenter
        sourceSize: Qt.size(Math.ceil(face.width * 5), Math.ceil(face.width * 5))
        smooth: true
        mipmap: Theme.pictureMipmaps
        asynchronous: true
    }
    Text {
        x: face.pad
        y: face.pad
        width: face.width - 2 * face.pad
        height: (face.sq.picture ? face.height * 0.42 : face.height) - 2 * face.pad
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        fontSizeMode: Text.Fit
        font.pixelSize: 40
        font.family: Theme.printFont
        font.bold: true
        text: face.sq.name
        color: face.sq.picture ? Theme.cream : Theme.stripYellow
        style: Text.Outline
        styleColor: Theme.ink
    }
}
