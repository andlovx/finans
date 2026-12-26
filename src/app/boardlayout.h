// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/board.h"

#include <QLineF>
#include <QPointF>
#include <QRectF>
#include <QVariantList>

// Board geometry for rendering, read from :/finans/data/board_layout.json.
// Each square gets a polygon outline, a label box and a marker anchor point,
// and a piece of the yellow number strip that runs beside the track.
struct SquareGeometry {
    int number = 0;
    QList<QPointF> polygon; // the square without its strip piece
    QList<QPointF> strip;   // empty when the segment has no strip
    QPointF numberCenter;
    qreal numberRotation = 0;
    qreal numberSize = 0; // strip thickness
    QString stripSide;    // the side of the label box next to the strip: top, bottom, left, right or empty
    QString forwardSide;  // the side of the label box facing the way the players move
    QString picture;      // the picture printed on the square, resources/pictures/<picture>.svg, or empty
    QPointF labelCenter;
    QSizeF labelSize;
    qreal labelRotation = 0;
    QPointF anchor;
    bool arc = false;
    // The two edges the square shares with the squares before and after it,
    // each from the strip out to the far edge (empty for a plain rectangle).
    QList<QLineF> sides;
    QRectF bounds;
};

class BoardLayout
{
public:
    static BoardLayout load(const QString &path, int squareCount, QString *error = nullptr);

    bool isValid() const { return !m_squares.isEmpty(); }
    const QList<SquareGeometry> &squares() const { return m_squares; }
    const SquareGeometry &square(int number) const { return m_squares.at(number - 1); }
    QVariantMap extras() const { return m_extras; } // bank, decks

private:
    QList<SquareGeometry> m_squares;
    QVariantMap m_extras;
};
