// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// The car: its side outline made thick with rounded-off edges, like a
// moulded game piece, with windows all round, four wheels, headlights and
// tail lights. About 100 units long along +x (the way it drives) and 44
// wide, standing on y = 0.
Node {
    id: car
    property color color: "#1c3394"
    // Polished: smoother, shinier paint, with crisp highlights (the "Glossy
    // pieces" setting; Board3D and Marker3D give it a room to reflect).
    property bool glossy: false

    PrincipledMaterial {
        id: paint
        baseColor: car.color
        roughness: car.glossy ? 0.1 : 0.3
        specularAmount: car.glossy ? 1 : 0.6
        cullMode: Material.NoCulling
    }
    PrincipledMaterial {
        id: glass
        baseColor: Qt.rgba(car.color.r * 0.25 + 0.1, car.color.g * 0.25 + 0.13, car.color.b * 0.25 + 0.18, 1)
        roughness: 0.08
        specularAmount: 1
        cullMode: Material.NoCulling
    }
    PrincipledMaterial { id: rubber; baseColor: "#1d1e23"; roughness: 0.8 }
    PrincipledMaterial { id: hub; baseColor: "#c9ced6"; roughness: 0.3 }
    PrincipledMaterial { id: headlamp; baseColor: "#fff6d0"; emissiveFactor: Qt.vector3d(0.8, 0.75, 0.5) }
    PrincipledMaterial { id: taillamp; baseColor: "#e0322a"; emissiveFactor: Qt.vector3d(0.5, 0.05, 0.03) }

    // The lower body, up to the waistline: a 1950s saloon with a rounded
    // nose and tail.
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 44
            bevel: 4
            outline: [
                Qt.point(-46, 8), Qt.point(44, 8),
                Qt.point(48, 10), Qt.point(50, 13), Qt.point(50.5, 17),
                Qt.point(49.5, 21), Qt.point(47, 23.5), Qt.point(43, 25),
                Qt.point(30, 26.5), Qt.point(20, 27.5), Qt.point(-30, 28.5),
                Qt.point(-38, 27.5), Qt.point(-44, 26),
                Qt.point(-48, 23.5), Qt.point(-50, 20), Qt.point(-50.5, 15),
                Qt.point(-49.5, 11), Qt.point(-48, 9)
            ]
        }
    }
    // The cabin, narrower than the body as on a real car; its lower part
    // sits inside the body.
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 34
            bevel: 4
            outline: [
                Qt.point(21, 20), Qt.point(21, 27),
                Qt.point(14, 34), Qt.point(10, 38),
                Qt.point(6, 39.5), Qt.point(-4, 40.5), Qt.point(-14, 40),
                Qt.point(-19, 38.5), Qt.point(-26, 33), Qt.point(-31, 28),
                Qt.point(-31, 20)
            ]
        }
    }
    // Side windows, front and rear with a door pillar between: panes a hair
    // proud of the cabin's flat sides, inside its rounded edges.
    Repeater3D {
        model: [
            [Qt.point(12.2, 29.4), Qt.point(6.5, 35.2), Qt.point(-1, 35.2), Qt.point(-1, 29.4)],
            [Qt.point(-3.5, 29.4), Qt.point(-3.5, 35.2), Qt.point(-16, 35.2), Qt.point(-22.6, 29.4)]
        ]
        Model {
            required property var modelData
            materials: glass
            geometry: ExtrudedGeometry {
                depth: 34.3
                bevel: 0
                outline: modelData
            }
        }
    }
    // Windscreen and rear window: thin panes lying just on the sloping front
    // and back of the cabin, narrower than it so paint frames them.
    Model {
        materials: glass
        geometry: ExtrudedGeometry {
            depth: 26
            bevel: 1
            outline: [
                Qt.point(19.5, 29.1), Qt.point(14.5, 34.5), Qt.point(11.3, 37.7),
                Qt.point(9.2, 35.7), Qt.point(12.4, 32.5), Qt.point(17.4, 27.1)
            ]
        }
    }
    Model {
        materials: glass
        geometry: ExtrudedGeometry {
            depth: 24
            bevel: 1
            outline: [
                Qt.point(-20.3, 38.4), Qt.point(-26.5, 33.5), Qt.point(-29.7, 29.9),
                Qt.point(-27.7, 27.8), Qt.point(-24.5, 31.4), Qt.point(-18.3, 36.3)
            ]
        }
    }
    // Wheels with hubcaps
    Repeater3D {
        model: [Qt.vector3d(30, 9, 20), Qt.vector3d(30, 9, -20), Qt.vector3d(-30, 9, 20), Qt.vector3d(-30, 9, -20)]
        Node {
            required property vector3d modelData
            position: modelData
            Model {
                source: "#Cylinder"
                eulerRotation.x: 90
                scale: Qt.vector3d(0.18, 0.07, 0.18)
                materials: rubber
            }
            Model {
                source: "#Cylinder"
                z: modelData.z > 0 ? 3.6 : -3.6
                eulerRotation.x: 90
                scale: Qt.vector3d(0.09, 0.01, 0.09)
                materials: hub
            }
        }
    }
    // Lights, front and back
    Repeater3D {
        model: [14, -14]
        Node {
            required property real modelData
            Model {
                source: "#Sphere"
                position: Qt.vector3d(49, 19, modelData)
                scale: Qt.vector3d(0.05, 0.055, 0.055)
                materials: headlamp
            }
            Model {
                source: "#Sphere"
                position: Qt.vector3d(-49.6, 19, modelData)
                scale: Qt.vector3d(0.04, 0.05, 0.05)
                materials: taillamp
            }
        }
    }
}
