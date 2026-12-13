// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D

// The materials of the buildings (House3D, Shop3D, Factory3D): walls in the
// owner's colour, roofs in a darker shade of it, light trim, dark glass.
Node {
    id: materials
    property color color: "#1c3394"
    property bool glossy: false

    readonly property PrincipledMaterial paint: PrincipledMaterial {
        baseColor: materials.color
        roughness: materials.glossy ? 0.15 : 0.45
        specularAmount: materials.glossy ? 1 : 0.5
        cullMode: Material.NoCulling
    }
    readonly property PrincipledMaterial roof: PrincipledMaterial {
        baseColor: Qt.darker(materials.color, 1.7)
        roughness: materials.glossy ? 0.2 : 0.6
        cullMode: Material.NoCulling
    }
    readonly property PrincipledMaterial trim: PrincipledMaterial {
        baseColor: "#f2ecdc"
        roughness: 0.5
        cullMode: Material.NoCulling
    }
    readonly property PrincipledMaterial glass: PrincipledMaterial {
        baseColor: Qt.rgba(materials.color.r * 0.2 + 0.12, materials.color.g * 0.2 + 0.16, materials.color.b * 0.2 + 0.22, 1)
        roughness: 0.1
        specularAmount: 1
        cullMode: Material.NoCulling
    }
    readonly property PrincipledMaterial dark: PrincipledMaterial {
        baseColor: "#3a3b40"
        roughness: 0.7
        cullMode: Material.NoCulling
    }
}
