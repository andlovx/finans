import QtQuick
import Finans

// The frame of every dialog and panel: a dark, slightly see-through surface
// with rounded corners and a border, as on the player's assets. `accent`
// colours the border (a player's colour, or the accent for the winner).
// See "Dialogs" in docs/DEVELOPMENT.md.
Rectangle {
    property color accent: Theme.surfaceBorder
    property bool opaque: false // nearly opaque, for long text
    radius: 10
    color: opaque ? Qt.rgba(Theme.surface.r, Theme.surface.g, Theme.surface.b, 0.98) : Theme.surface
    border.color: accent
    border.width: 3
}
