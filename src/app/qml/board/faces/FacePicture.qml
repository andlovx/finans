// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// One of our drawings (resources/pictures), fitted into its box.
Image {
    required property Item face // the SquareFace
    property rect box
    property real inset: face.pad * 0.5
    x: box.x + inset
    y: box.y + inset
    width: Math.max(1, box.width - 2 * inset)
    height: Math.max(1, box.height - 2 * inset)
    source: face.sq.picture || ""
    fillMode: Image.PreserveAspectFit
    // Drawn sharp enough for the closest camera.
    sourceSize: Qt.size(Math.ceil(width * 5), Math.ceil(height * 5))
    smooth: true
    mipmap: Theme.pictureMipmaps
    asynchronous: true
}
