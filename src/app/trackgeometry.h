// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QRectF>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <QtQuick3D/QQuick3DGeometry>

// The squares of the 3D board raised like a road above the rest of it
// (Board3D): each square's outline (and its number strip's) lifted to
// `height`, in board units, with x across and z down the board (y up).
// `part` picks what is made: the tops, textured with the printed board
// (`uvRect` is the part of the board, in board units, that the texture
// covers), or the sides, the kerb down to the board, only along the road's
// edges (not between squares that touch).
class TrackGeometry : public QQuick3DGeometry
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantList outlines READ outlines WRITE setOutlines NOTIFY outlinesChanged)
    Q_PROPERTY(qreal height READ height WRITE setHeight NOTIFY heightChanged)
    Q_PROPERTY(Part part READ part WRITE setPart NOTIFY partChanged)
    Q_PROPERTY(QRectF uvRect READ uvRect WRITE setUvRect NOTIFY uvRectChanged)

public:
    enum class Part { Top, Sides };
    Q_ENUM(Part)

    explicit TrackGeometry(QQuick3DObject *parent = nullptr);

    QVariantList outlines() const { return m_outlines; }
    void setOutlines(const QVariantList &outlines);
    qreal height() const { return m_height; }
    void setHeight(qreal height);
    Part part() const { return m_part; }
    void setPart(Part part);
    QRectF uvRect() const { return m_uvRect; }
    void setUvRect(const QRectF &rect);

signals:
    void outlinesChanged();
    void heightChanged();
    void partChanged();
    void uvRectChanged();

private:
    void rebuild();

    QVariantList m_outlines;
    qreal m_height = 5;
    Part m_part = Part::Top;
    QRectF m_uvRect{-14, -14, 1028, 1028};
};
