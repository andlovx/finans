// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A window of the game: the game window, the menu window and the rules
// window. Gives them all the same dark controls.
ApplicationWindow {
    // Dark controls everywhere (text fields, combo boxes and their lists,
    // spin boxes, dialogs), to go with the dark dialogs. See "Dialogs" in
    // docs/DEVELOPMENT.md.
    palette {
        window: "#1b212b"
        windowText: Theme.surfaceText
        base: "#232a36"
        alternateBase: "#1b212b"
        text: Theme.surfaceText
        button: "#2a313d"
        buttonText: Theme.surfaceText
        brightText: "#ffffff"
        highlight: Theme.accent
        highlightedText: "#ffffff"
        placeholderText: Theme.surfaceTextDim
        toolTipBase: "#1b212b"
        toolTipText: Theme.surfaceText
        link: Theme.accent
        light: "#3a4250"
        midlight: "#323946"
        mid: "#262c36"
        dark: "#141820"
        shadow: "#000000"
        disabled.windowText: "#6c7584"
        disabled.text: "#6c7584"
        disabled.buttonText: "#6c7584"
    }
}
