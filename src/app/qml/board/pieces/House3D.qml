// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// A house: walls in the owner's colour under a pitched roof of a darker
// shade, gable to the front, with a door, windows and a chimney. About 46
// units wide (x), 40 deep (z) and 46 high, standing on y = 0 and facing +z.
Node {
    id: house
    property color color: "#1c3394"
    property bool glossy: false

    BuildingMaterials {
        id: m
        color: house.color
        glossy: house.glossy
    }

    // The walls, gable to the front.
    Model {
        materials: m.paint
        geometry: ExtrudedGeometry {
            depth: 36
            bevel: 1.2
            outline: [Qt.point(-18, 0), Qt.point(18, 0), Qt.point(18, 21.5), Qt.point(0, 39.5), Qt.point(-18, 21.5)]
        }
    }
    // The roof: two slabs meeting at the ridge, overhanging the walls.
    Model {
        materials: m.roof
        geometry: ExtrudedGeometry {
            depth: 41
            bevel: 0.8
            outline: [Qt.point(-23, 20), Qt.point(0, 43.5), Qt.point(23, 20), Qt.point(19, 20), Qt.point(0, 39.5),
                      Qt.point(-19, 20)]
        }
    }
    // The chimney, through the roof on the right.
    Model {
        source: "#Cube"
        materials: m.roof
        position: Qt.vector3d(10, 36, -7)
        scale: Qt.vector3d(0.055, 0.16, 0.055)
    }

    // Door and windows on the front, a window in the gable and two down
    // each side.
    Model {
        source: "#Cube"
        materials: m.trim
        position: Qt.vector3d(-7, 6.5, 18.2)
        scale: Qt.vector3d(0.075, 0.13, 0.008)
    }
    Model {
        source: "#Cube"
        materials: m.glass
        position: Qt.vector3d(8, 12, 18.2)
        scale: Qt.vector3d(0.075, 0.075, 0.008)
    }
    Model {
        source: "#Cube"
        materials: m.glass
        position: Qt.vector3d(0, 28, 18.2)
        scale: Qt.vector3d(0.06, 0.06, 0.008)
    }
    Repeater3D {
        model: [Qt.vector3d(18.2, 12, -8), Qt.vector3d(18.2, 12, 8), Qt.vector3d(-18.2, 12, -8), Qt.vector3d(-18.2, 12, 8)]
        Model {
            required property vector3d modelData
            source: "#Cube"
            materials: m.glass
            position: modelData
            scale: Qt.vector3d(0.008, 0.075, 0.075)
        }
    }
}
