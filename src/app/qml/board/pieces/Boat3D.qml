// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// The boat, long and low like the glass piece of the original game: a
// slender hull with a sharp, raked bow and a rounded stern, its sides
// sloping in to the keel; a wooden deck; a long low deckhouse with
// portholes, the bridge at its forward end, two ventilators and a mast.
// About 150 units long along +x (the way it sails) and 32 wide, standing
// on y = 0.
Node {
    id: boat
    property color color: "#12957a"
    // Polished: smoother, shinier paint, with crisp highlights (the "Glossy
    // pieces" setting; Board3D and Marker3D give it a room to reflect).
    property bool glossy: false

    PrincipledMaterial {
        id: paint
        baseColor: boat.color
        roughness: boat.glossy ? 0.1 : 0.3
        specularAmount: boat.glossy ? 1 : 0.6
        cullMode: Material.NoCulling
    }
    PrincipledMaterial {
        id: dark
        baseColor: Qt.rgba(boat.color.r * 0.38 + 0.04, boat.color.g * 0.38 + 0.04, boat.color.b * 0.38 + 0.05, 1)
        roughness: boat.glossy ? 0.22 : 0.45
        specularAmount: 0.5
        cullMode: Material.NoCulling
    }
    PrincipledMaterial {
        id: glass
        baseColor: Qt.rgba(boat.color.r * 0.25 + 0.1, boat.color.g * 0.25 + 0.13, boat.color.b * 0.25 + 0.18, 1)
        roughness: 0.08
        specularAmount: 1
        cullMode: Material.NoCulling
    }
    // The deck a lighter shade of the hull, as on the one-colour glass piece.
    PrincipledMaterial {
        id: deck
        baseColor: Qt.rgba(boat.color.r * 0.7 + 0.22, boat.color.g * 0.7 + 0.22, boat.color.b * 0.7 + 0.2, 1)
        roughness: 0.6
    }

    // The deck plan, half of it: the hull is this outline mirrored, made
    // thick downwards and smaller at the keel.
    readonly property var plan: [
        Qt.point(75, 0), Qt.point(68, 3.6), Qt.point(56, 8.6), Qt.point(40, 12.8),
        Qt.point(22, 15.3), Qt.point(0, 16), Qt.point(-52, 16), Qt.point(-63, 14.8),
        Qt.point(-70, 12), Qt.point(-73.6, 7), Qt.point(-74.4, 0)
    ]
    function mirrored(half, s) {
        const out = []
        for (let i = 0; i < half.length; ++i)
            out.push(Qt.point(half[i].x * s, half[i].y * s))
        for (let i = half.length - 2; i > 0; --i)
            out.push(Qt.point(half[i].x * s, -half[i].y * s))
        return out
    }
    function box(x0, y0, x1, y1) {
        return [Qt.point(x1, y0), Qt.point(x1, y1), Qt.point(x0, y1), Qt.point(x0, y0)]
    }

    // The hull, lying with its deck up (the geometry's front cap): painted
    // above the waterline, dark below it.
    Model {
        y: 15
        eulerRotation.x: -90
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 14
            bevel: 2.2
            taper: 0.9
            outline: boat.mirrored(boat.plan, 1)
        }
    }
    Model {
        y: 4
        eulerRotation.x: -90
        materials: dark
        geometry: ExtrudedGeometry {
            depth: 8
            bevel: 1
            taper: 0.94
            outline: boat.mirrored(boat.plan, 0.9)
        }
    }
    // The deck, inside the gunwale.
    Model {
        y: 22
        eulerRotation.x: -90
        materials: deck
        geometry: ExtrudedGeometry {
            depth: 1
            bevel: 0.3
            outline: boat.mirrored(boat.plan, 0.88)
        }
    }

    // The deckhouse along most of the deck, with portholes in each side.
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 21
            bevel: 2
            outline: boat.box(-58, 21, 24, 30)
        }
    }
    Repeater3D {
        model: [-50, -40, -30, -20, -10, 0, 10].reduce((all, x) => all.concat([Qt.vector2d(x, 9), Qt.vector2d(x, -9)]), [])
        Model {
            required property vector2d modelData
            source: "#Cylinder"
            position: Qt.vector3d(modelData.x, 25.5, modelData.y * 10.5 / 9)
            eulerRotation.x: 90
            scale: Qt.vector3d(0.032, 0.004, 0.032)
            materials: glass
        }
    }
    // The bridge at its forward end, with windows in front and each side,
    // and the mast on top.
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 17
            bevel: 1.8
            outline: boat.box(6, 29, 24, 39)
        }
    }
    Model {
        materials: glass
        geometry: ExtrudedGeometry {
            depth: 17.3
            bevel: 0
            outline: boat.box(10, 33.5, 20.5, 36.5)
        }
    }
    Model {
        source: "#Cube"
        position: Qt.vector3d(24.2, 35, 0)
        scale: Qt.vector3d(0.006, 0.03, 0.125)
        materials: glass
    }
    Model {
        source: "#Cylinder"
        position: Qt.vector3d(14, 44, 0)
        scale: Qt.vector3d(0.014, 0.1, 0.014)
        materials: dark
    }
    // Two round ventilators on the deckhouse roof, and a hatch forward.
    Repeater3D {
        model: [-14, -40]
        Node {
            required property real modelData
            x: modelData
            Model {
                source: "#Cylinder"
                y: 32
                scale: Qt.vector3d(0.07, 0.05, 0.07)
                materials: paint
            }
            Model {
                source: "#Sphere"
                y: 34.5
                scale: Qt.vector3d(0.07, 0.045, 0.07)
                materials: paint
            }
        }
    }
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 13
            bevel: 1.2
            outline: boat.box(32, 21, 44, 25.5)
        }
    }
}
