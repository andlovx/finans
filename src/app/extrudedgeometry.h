// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>
#include <QPointF>
#include <QtQml/qqmlregistration.h>
#include <QtQuick3D/QQuick3DGeometry>

// A flat outline made thick, with bevelled edges: the body of a 3D game piece
// (see qml/board/pieces). The outline lies in the x-y plane and is extruded
// along z, centred on z = 0. The sides are smooth-shaded except at sharp
// corners, so a finely drawn curve looks round. With a taper below 1 the
// back (z < 0) is that much smaller, about the origin: extruded from its
// deck plan, a boat's hull.
class ExtrudedGeometry : public QQuick3DGeometry
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QList<QPointF> outline READ outline WRITE setOutline NOTIFY outlineChanged)
    Q_PROPERTY(qreal depth READ depth WRITE setDepth NOTIFY depthChanged)
    Q_PROPERTY(qreal bevel READ bevel WRITE setBevel NOTIFY bevelChanged)
    Q_PROPERTY(qreal taper READ taper WRITE setTaper NOTIFY taperChanged)

public:
    explicit ExtrudedGeometry(QQuick3DObject *parent = nullptr);

    QList<QPointF> outline() const { return m_outline; }
    void setOutline(const QList<QPointF> &outline);
    qreal depth() const { return m_depth; }
    void setDepth(qreal depth);
    qreal bevel() const { return m_bevel; }
    void setBevel(qreal bevel);
    qreal taper() const { return m_taper; }
    void setTaper(qreal taper);

signals:
    void outlineChanged();
    void depthChanged();
    void bevelChanged();
    void taperChanged();

private:
    void rebuild();

    QList<QPointF> m_outline;
    qreal m_depth = 40;
    qreal m_bevel = 3;
    qreal m_taper = 1;
};
