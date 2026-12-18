// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Finans

// A drop-down list that matches FinansButton, its list a dark rounded panel.
// A list that needs its own entries uses FinansComboDelegate, as the default
// delegate here does.
ComboBox {
    id: control
    font.pixelSize: 15
    leftPadding: 12
    rightPadding: 34
    implicitContentWidthPolicy: ComboBox.WidestText

    delegate: FinansComboDelegate { combo: control }

    contentItem: Text {
        text: control.displayText
        font.pixelSize: control.font.pixelSize
        color: control.enabled ? Theme.surfaceText : Theme.surfaceTextDim
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    // A chevron, pointing up while the list is open.
    indicator: Canvas {
        x: control.width - width - 12
        y: (control.height - height) / 2
        width: 12
        height: 7
        rotation: control.popup.visible ? 180 : 0
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = control.enabled ? Theme.surfaceText : Theme.surfaceTextDim
            ctx.lineWidth = 2
            ctx.lineCap = "round"
            ctx.lineJoin = "round"
            ctx.beginPath()
            ctx.moveTo(1, 1)
            ctx.lineTo(width / 2, height - 1)
            ctx.lineTo(width - 1, 1)
            ctx.stroke()
        }
        Connections {
            target: control
            function onEnabledChanged() { control.indicator.requestPaint() }
        }
    }

    background: FieldBackground {
        active: control.visualFocus || control.popup.visible
        hovered: control.hovered
        usable: control.enabled
    }

    popup: Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, 320)
        padding: 4
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
        background: Rectangle {
            radius: 6
            color: "#1b212b"
            border.color: Theme.surfaceBorder
        }
    }
}
