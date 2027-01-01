// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The card of a start page (new game, saved games, join, lobby) in the menu
// window: up to `cardWidth` by `cardHeight` in the middle of the window,
// with a shadow; on a phone the whole screen, with no corners, edge or
// shadow. Put the content inside, `padding` from the edge.
DialogBackground {
    id: card
    property real cardWidth: 720
    property real cardHeight: 640
    readonly property real padding: Theme.phone ? 16 : Theme.dialogPadding

    anchors.centerIn: parent
    width: Theme.phone ? parent.width : Math.min(parent.width - 40, cardWidth)
    height: Theme.phone ? parent.height : Math.min(parent.height - 40, cardHeight)
    opaque: true // on the see-through menu window
    radius: Theme.phone ? 0 : 10
    border.width: Theme.phone ? 0 : Qt.colorEqual(accent, Theme.surfaceBorder) ? 1 : 3

    CardShadow { visible: !Theme.phone }
}
