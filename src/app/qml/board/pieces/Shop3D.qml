// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// A shop: a low, wide block with a flat roof behind a cornice, a big shop
// window under a light awning, a door and a sign board. About 53 units wide
// (x), 44 deep (z, with the awning) and 31 high, standing on y = 0 and
// facing +z.
Node {
    id: shop
    property color color: "#1c3394"
    property bool glossy: false

    BuildingMaterials {
        id: m
        color: shop.color
        glossy: shop.glossy
    }

    // The block.
    Model {
        materials: m.paint
        geometry: ExtrudedGeometry {
            depth: 34
            bevel: 1.2
            outline: [Qt.point(-25, 0), Qt.point(25, 0), Qt.point(25, 28), Qt.point(-25, 28)]
        }
    }
    // The cornice round the roof.
    Model {
        materials: m.roof
        geometry: ExtrudedGeometry {
            depth: 36.5
            bevel: 0.8
            outline: [Qt.point(-26.5, 27), Qt.point(26.5, 27), Qt.point(26.5, 31), Qt.point(-26.5, 31)]
        }
    }
    // The shop window and the door beside it.
    Model {
        source: "#Cube"
        materials: m.glass
        position: Qt.vector3d(-6, 9.5, 17.2)
        scale: Qt.vector3d(0.32, 0.13, 0.008)
    }
    Model {
        source: "#Cube"
        materials: m.trim
        position: Qt.vector3d(17, 7.5, 17.2)
        scale: Qt.vector3d(0.08, 0.15, 0.008)
    }
    // The sign board over the awning.
    Model {
        source: "#Cube"
        materials: m.trim
        position: Qt.vector3d(0, 23, 17.2)
        scale: Qt.vector3d(0.42, 0.05, 0.008)
    }
    // The awning: sloping out and down from the wall over the window. Drawn
    // as a profile across it (y up, x out from the wall), turned to run
    // along the front.
    Model {
        materials: m.trim
        position: Qt.vector3d(-6, 0, 0)
        eulerRotation.y: 90
        geometry: ExtrudedGeometry {
            depth: 36
            bevel: 0.6
            // Turned a quarter, the profile's x runs towards -z: so the
            // wall's face (z = 17) is at x = -17.
            outline: [Qt.point(-17, 20), Qt.point(-17, 18.5), Qt.point(-25.5, 14.5), Qt.point(-25.5, 16)]
        }
    }
    // Side windows.
    Repeater3D {
        model: [Qt.vector3d(25.2, 14, 0), Qt.vector3d(-25.2, 14, 0)]
        Model {
            required property vector3d modelData
            source: "#Cube"
            materials: m.glass
            position: modelData
            scale: Qt.vector3d(0.008, 0.08, 0.16)
        }
    }
}
