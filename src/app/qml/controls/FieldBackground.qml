// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Finans

// The frame of every input (text field, list, number box), shaped like
// FinansButton: as tall, as round, a dark fill and a thin edge, the edge in
// the accent colour while the input is in use.
Rectangle {
    property bool active: false  // has the focus, or its list is open
    property bool hovered: false
    property bool usable: true
    implicitWidth: 120
    implicitHeight: 40
    radius: 6
    color: !usable ? "transparent" : hovered ? Theme.surfaceHover : Theme.surfaceRaised
    border.width: active ? 2 : 1
    border.color: active ? Theme.accent : Theme.surfaceBorder
}
