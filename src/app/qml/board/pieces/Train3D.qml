// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// The train: a small steam locomotive, like the picture piece. A round
// boiler with chimney and dome on a running board, a cab with windows at
// the back, a cowcatcher in front, three coupled driving wheels and a
// trailing wheel. About 100 units long along +x (the way it runs) and 42
// wide, standing on y = 0.
Node {
    id: train
    property color color: "#c81f3c"
    // Polished: smoother, shinier paint, with crisp highlights (the "Glossy
    // pieces" setting; Board3D and Marker3D give it a room to reflect).
    property bool glossy: false

    PrincipledMaterial {
        id: paint
        baseColor: train.color
        roughness: train.glossy ? 0.1 : 0.3
        specularAmount: train.glossy ? 1 : 0.6
        cullMode: Material.NoCulling
    }
    // The frame, wheels and smokebox: the colour much darker, as in the
    // picture piece.
    PrincipledMaterial {
        id: dark
        baseColor: Qt.rgba(train.color.r * 0.38 + 0.04, train.color.g * 0.38 + 0.04, train.color.b * 0.38 + 0.05, 1)
        roughness: train.glossy ? 0.22 : 0.45
        specularAmount: 0.5
        cullMode: Material.NoCulling
    }
    PrincipledMaterial {
        id: glass
        baseColor: Qt.rgba(train.color.r * 0.25 + 0.1, train.color.g * 0.25 + 0.13, train.color.b * 0.25 + 0.18, 1)
        roughness: 0.08
        specularAmount: 1
        cullMode: Material.NoCulling
    }
    PrincipledMaterial { id: steel; baseColor: "#c9ced6"; roughness: 0.3 }
    PrincipledMaterial { id: headlamp; baseColor: "#fff6d0"; emissiveFactor: Qt.vector3d(0.8, 0.75, 0.5) }

    // The running board everything stands on, with buffers in front.
    Model {
        materials: dark
        geometry: ExtrudedGeometry {
            depth: 34
            bevel: 1.5
            outline: [Qt.point(45.6, 11.4), Qt.point(45.6, 17.1), Qt.point(-51.3, 17.1), Qt.point(-51.3, 11.4)]
        }
    }
    Repeater3D {
        model: [12, -12]
        Model {
            required property real modelData
            source: "#Cylinder"
            position: Qt.vector3d(47.5, 14.2, modelData)
            eulerRotation.z: 90
            scale: Qt.vector3d(0.05, 0.05, 0.05)
            materials: steel
        }
    }
    // The cowcatcher: a wedge under the front.
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 30
            bevel: 1.5
            outline: [Qt.point(50.4, 3.5), Qt.point(42.8, 24), Qt.point(42.8, 3.5)]
        }
    }
    // The boiler, lying along the running board, with the smokebox door on
    // its front and the lamp above it.
    Model {
        source: "#Cylinder"
        position: Qt.vector3d(13.3, 27.5, 0)
        eulerRotation.z: 90
        scale: Qt.vector3d(0.22, 0.61, 0.22)
        materials: paint
    }
    Model {
        source: "#Cylinder"
        position: Qt.vector3d(43.9, 27.5, 0)
        eulerRotation.z: 90
        scale: Qt.vector3d(0.17, 0.012, 0.17)
        materials: dark
    }
    Model {
        source: "#Sphere"
        position: Qt.vector3d(42, 40, 0)
        scale: Qt.vector3d(0.05, 0.05, 0.05)
        materials: headlamp
    }
    // The chimney, flared at the top, and the steam dome.
    Model {
        source: "#Cylinder"
        position: Qt.vector3d(32, 43, 0)
        scale: Qt.vector3d(0.09, 0.16, 0.09)
        materials: paint
    }
    Model {
        source: "#Cylinder"
        position: Qt.vector3d(32, 52.5, 0)
        scale: Qt.vector3d(0.14, 0.06, 0.14)
        materials: paint
    }
    Model {
        source: "#Sphere"
        position: Qt.vector3d(9.5, 37.5, 0)
        scale: Qt.vector3d(0.12, 0.12, 0.12)
        materials: paint
    }
    // The cab, with a rounded roof overhanging it.
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 38
            bevel: 3
            outline: [Qt.point(-13.3, 16), Qt.point(-13.3, 49), Qt.point(-47.5, 49), Qt.point(-47.5, 16)]
        }
    }
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 42
            bevel: 2
            outline: [
                Qt.point(-9.5, 47.5), Qt.point(-9.5, 51), Qt.point(-20, 53.3),
                Qt.point(-30.4, 54), Qt.point(-41, 53.3), Qt.point(-51.3, 51),
                Qt.point(-51.3, 47.5)
            ]
        }
    }
    // Cab windows: one in each side, flush like the car's, and one each
    // side of the boiler in front.
    Model {
        materials: glass
        geometry: ExtrudedGeometry {
            depth: 38.3
            bevel: 0
            outline: [Qt.point(-21, 33), Qt.point(-21, 44.5), Qt.point(-36, 44.5), Qt.point(-36, 33)]
        }
    }
    Repeater3D {
        model: [14.5, -14.5]
        Model {
            required property real modelData
            source: "#Cube"
            position: Qt.vector3d(-13.1, 40.5, modelData)
            scale: Qt.vector3d(0.006, 0.08, 0.06)
            materials: glass
        }
    }
    // Wheels: three coupled driving wheels and a small trailing one each
    // side, with steel hubs and coupling rods.
    Repeater3D {
        model: [
            Qt.vector4d(28.5, 7.6, 19, 7.6), Qt.vector4d(9.5, 7.6, 19, 7.6), Qt.vector4d(-9.5, 7.6, 19, 7.6), Qt.vector4d(-36, 5.7, 19, 5.7),
            Qt.vector4d(28.5, 7.6, -19, 7.6), Qt.vector4d(9.5, 7.6, -19, 7.6), Qt.vector4d(-9.5, 7.6, -19, 7.6), Qt.vector4d(-36, 5.7, -19, 5.7)
        ]
        Node {
            required property vector4d modelData
            position: Qt.vector3d(modelData.x, modelData.y, modelData.z)
            Model {
                source: "#Cylinder"
                eulerRotation.x: 90
                scale: Qt.vector3d(modelData.w / 50, 0.05, modelData.w / 50)
                materials: dark
            }
            Model {
                source: "#Cylinder"
                z: modelData.z > 0 ? 2.8 : -2.8
                eulerRotation.x: 90
                scale: Qt.vector3d(modelData.w / 125, 0.01, modelData.w / 125)
                materials: steel
            }
        }
    }
    Repeater3D {
        model: [22, -22]
        Model {
            required property real modelData
            source: "#Cube"
            position: Qt.vector3d(9.5, 5.5, modelData)
            scale: Qt.vector3d(0.42, 0.02, 0.01)
            materials: steel
        }
    }
}
