// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Finans

// Menu entry with its keyboard shortcut shown on the right (not on Android,
// where there is seldom a keyboard), and a plain check mark on the chosen
// item instead of a checkbox on every item.
MenuItem {
    id: item
    property string key
    // A plain check mark on the chosen item instead of a checkbox on every item.
    indicator: Text {
        x: item.mirrored ? item.width - width - item.rightPadding : item.leftPadding
        y: item.topPadding + (item.availableHeight - height) / 2
        width: 16
        visible: item.checkable
        text: item.checked ? "✓" : ""
        font.pixelSize: item.font.pixelSize
        font.bold: true
        color: Theme.surfaceText
    }
    contentItem: Item {
        // Dimmed when it cannot be chosen.
        opacity: item.enabled ? 1 : 0.4
        implicitWidth: row.implicitWidth + row.anchors.leftMargin
        implicitHeight: row.implicitHeight
        RowLayout {
            id: row
            anchors.fill: parent
            anchors.leftMargin: item.indicator ? item.indicator.width + item.spacing : 0
            spacing: 24
            Label {
                Layout.fillWidth: true
                text: item.text
                font: item.font
                color: item.highlighted ? item.palette.highlightedText : item.palette.windowText
            }
            Label {
                visible: item.key !== "" && Qt.platform.os !== "android"
                text: item.key
                font: item.font
                opacity: 0.6
                color: item.highlighted ? item.palette.highlightedText : item.palette.windowText
            }
        }
    }
}
