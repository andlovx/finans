// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick3D
import Finans

// The plane, a jet like the piece of the original game: a long fuselage
// with a pointed, dark nose and a canopy, swept wings, swept tailplanes and
// a tall swept fin. It flies a little above the board (its shadow lies
// below it). About 132 units long along +x (the way it flies) and 92 across
// the wings; the fuselage's axis is at y = 0.
Node {
    id: plane
    property color color: "#e8521f"
    // Polished: smoother, shinier paint, with crisp highlights (the "Glossy
    // pieces" setting; Board3D and Marker3D give it a room to reflect).
    property bool glossy: false

    PrincipledMaterial {
        id: paint
        baseColor: plane.color
        roughness: plane.glossy ? 0.1 : 0.3
        specularAmount: plane.glossy ? 1 : 0.6
        cullMode: Material.NoCulling
    }
    PrincipledMaterial {
        id: dark
        baseColor: Qt.rgba(plane.color.r * 0.3 + 0.03, plane.color.g * 0.3 + 0.03, plane.color.b * 0.3 + 0.03, 1)
        roughness: plane.glossy ? 0.22 : 0.4
        specularAmount: 0.5
        cullMode: Material.NoCulling
    }
    PrincipledMaterial {
        id: glass
        baseColor: "#2a3442"
        roughness: 0.06
        specularAmount: 1
        cullMode: Material.NoCulling
    }

    // Half of a flat part's outline, as seen from above (x forward, y out to
    // the side), from the centre line round to the centre line; mirrored to
    // make the whole.
    function mirrored(half) {
        const out = []
        for (let i = 0; i < half.length; ++i)
            out.push(Qt.point(half[i].x, half[i].y))
        for (let i = half.length - 2; i > 0; --i)
            out.push(Qt.point(half[i].x, -half[i].y))
        return out
    }

    // The fuselage: a long, slim spindle, its nose dark, with the canopy
    // over the cockpit and the jet pipe at the tail.
    Model {
        source: "#Sphere"
        scale: Qt.vector3d(1.32, 0.18, 0.18)
        materials: paint
    }
    Model {
        source: "#Sphere"
        x: 56.5
        scale: Qt.vector3d(0.24, 0.07, 0.07)
        materials: dark
    }
    Model {
        source: "#Sphere"
        position: Qt.vector3d(30, 6.2, 0)
        scale: Qt.vector3d(0.26, 0.08, 0.1)
        materials: glass
    }
    Model {
        source: "#Cylinder"
        x: -61
        eulerRotation.z: 90
        scale: Qt.vector3d(0.07, 0.06, 0.07)
        materials: dark
    }

    // The wings, swept back, lying flat through the fuselage a little
    // below its axis.
    Model {
        y: -2
        eulerRotation.x: -90
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 2.6
            bevel: 0.9
            outline: plane.mirrored([
                Qt.point(18, 0), Qt.point(16, 6), Qt.point(-10, 44), Qt.point(-14, 46),
                Qt.point(-24, 46), Qt.point(-26, 43), Qt.point(-30, 6), Qt.point(-30, 0)
            ])
        }
    }
    // The tailplanes.
    Model {
        y: 1
        eulerRotation.x: -90
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 2
            bevel: 0.7
            outline: plane.mirrored([
                Qt.point(-40, 0), Qt.point(-42, 4), Qt.point(-54, 21), Qt.point(-61, 21),
                Qt.point(-62, 4), Qt.point(-62, 0)
            ])
        }
    }
    // The fin, standing up from the tail.
    Model {
        materials: paint
        geometry: ExtrudedGeometry {
            depth: 2.2
            bevel: 0.8
            outline: [
                Qt.point(-36, 4), Qt.point(-56, 26), Qt.point(-64, 27), Qt.point(-66, 25),
                Qt.point(-64, 3)
            ]
        }
    }
}
