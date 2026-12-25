// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Take a card: bold capitals.
BoardPrint {
    box: Qt.rect(face.pad, face.pad, face.width - 2 * face.pad, face.height - 2 * face.pad)
    text: face.printText(face.sq.name.toUpperCase())
    font.weight: Font.Bold
    size: 12
}
