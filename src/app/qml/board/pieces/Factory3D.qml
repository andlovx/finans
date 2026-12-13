// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// A factory: a hall with a saw-tooth roof, glazed on the steep faces, a
// row of windows and a gate in front, and a tall chimney at the back. About
// 56 units wide (x), 38 deep (z) and 56 high to the top of the chimney,
// standing on y = 0 and facing +z.
Node {
    id: factory
    property color color: "#1c3394"
    property bool glossy: false

    BuildingMaterials {
        id: m
        color: factory.color
        glossy: factory.glossy
    }

    // The hall, its saw-tooth roof rising to the right in three teeth.
    Model {
        materials: m.paint
        geometry: ExtrudedGeometry {
            depth: 36
            bevel: 1.0
            outline: [Qt.point(-27, 0), Qt.point(27, 0), Qt.point(27, 30), Qt.point(9, 20), Qt.point(9, 30),
                      Qt.point(-9, 20), Qt.point(-9, 30), Qt.point(-27, 20)]
        }
    }
    // The glazing on the steep faces of the teeth.
    Repeater3D {
        model: [-9, 9]
        Model {
            required property real modelData
            source: "#Cube"
            materials: m.glass
            position: Qt.vector3d(modelData + 0.5, 25, 0)
            scale: Qt.vector3d(0.008, 0.08, 0.32)
        }
    }
    // The roofs of the teeth, a darker shade, lying on the slopes.
    Repeater3D {
        model: [-18, 0, 18]
        Model {
            required property real modelData
            source: "#Cube"
            materials: m.roof
            position: Qt.vector3d(modelData, 25.4, 0)
            eulerRotation.z: Math.atan2(10, 18) * 180 / Math.PI
            scale: Qt.vector3d(0.205, 0.012, 0.37)
        }
    }
    // Windows and a gate on the front.
    Repeater3D {
        model: [-19, -9, 1]
        Model {
            required property real modelData
            source: "#Cube"
            materials: m.glass
            position: Qt.vector3d(modelData, 12, 18.2)
            scale: Qt.vector3d(0.065, 0.075, 0.008)
        }
    }
    Model {
        source: "#Cube"
        materials: m.dark
        position: Qt.vector3d(16, 7, 18.2)
        scale: Qt.vector3d(0.12, 0.14, 0.008)
    }
    // The chimney, at the back on the left, with a band near the top.
    Model {
        source: "#Cylinder"
        materials: m.roof
        position: Qt.vector3d(-17, 28, -10)
        scale: Qt.vector3d(0.075, 0.56, 0.075)
    }
    Model {
        source: "#Cylinder"
        materials: m.trim
        position: Qt.vector3d(-17, 51, -10)
        scale: Qt.vector3d(0.085, 0.03, 0.085)
    }
}
