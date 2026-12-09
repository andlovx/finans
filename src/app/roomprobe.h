// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtQml/qqmlregistration.h>
#include <QtQuick3D/QQuick3DTextureData>

// What a glossy game piece reflects (Marker3D): a room around it, as a
// panorama (across is all the way round, top to bottom is from straight up
// to straight down). A dim room, as in a photographer's studio, with small
// lamps above and a dark wooden table below. High dynamic range, so the
// lamps are much brighter than white: crisp highlights, while the paint
// keeps its colour. Made here, as a light probe cannot be drawn by
// a QML item.
class RoomProbe : public QQuick3DTextureData
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit RoomProbe(QQuick3DObject *parent = nullptr);
};
