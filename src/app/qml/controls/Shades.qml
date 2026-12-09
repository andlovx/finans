// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Singleton
import QtQuick

// How many shades over the whole window are showing (see Shade). While one
// is, the board's own shade stands aside, so that two popups do not darken
// the board twice.
QtObject {
    property int overWindow: 0
}
