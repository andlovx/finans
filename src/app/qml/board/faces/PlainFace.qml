// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// Any other square: its name.
BoardPrint {
    box: Qt.rect(0, 0, face.width, face.height)
    text: face.printText(face.sq.name)
}
