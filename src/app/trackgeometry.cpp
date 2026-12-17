// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "trackgeometry.h"

#include <QHash>
#include <QPointF>
#include <QVector2D>
#include <QVector3D>

#include <algorithm>
#include <cmath>

namespace {

struct Vertex
{
    QVector3D position;
    QVector3D normal;
    QVector2D uv;
};

double signedArea(const QList<QPointF> &p)
{
    double a = 0;
    for (qsizetype i = 0; i < p.size(); ++i) {
        const QPointF &u = p[i];
        const QPointF &v = p[(i + 1) % p.size()];
        a += u.x() * v.y() - v.x() * u.y();
    }
    return a / 2;
}

double cross(QPointF o, QPointF a, QPointF b)
{
    return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x());
}

bool inTriangle(QPointF p, QPointF a, QPointF b, QPointF c)
{
    return cross(a, b, p) >= 0 && cross(b, c, p) >= 0 && cross(c, a, p) >= 0;
}

// Ear clipping of a simple polygon whose signed area is positive: index
// triples. (The squares round the bank are ring pieces, not convex.)
QList<int> triangulate(const QList<QPointF> &p)
{
    QList<int> left;
    for (int i = 0; i < p.size(); ++i)
        left.append(i);
    QList<int> out;
    int guard = 0;
    while (left.size() > 3 && guard < 10000) {
        ++guard;
        bool clipped = false;
        for (qsizetype i = 0; i < left.size(); ++i) {
            const int a = left[(i + left.size() - 1) % left.size()];
            const int b = left[i];
            const int c = left[(i + 1) % left.size()];
            if (cross(p[a], p[b], p[c]) <= 0)
                continue;
            bool empty = true;
            for (int j : left) {
                if (j != a && j != b && j != c && inTriangle(p[j], p[a], p[b], p[c])) {
                    empty = false;
                    break;
                }
            }
            if (!empty)
                continue;
            out << a << b << c;
            left.removeAt(i);
            clipped = true;
            break;
        }
        if (!clipped)
            break;
    }
    if (left.size() == 3)
        out << left[0] << left[1] << left[2];
    return out;
}

// An outline from QML: a list of points, the closing one dropped.
QList<QPointF> toPolygon(const QVariant &v)
{
    QList<QPointF> p;
    for (const QVariant &x : v.toList()) {
        if (x.canConvert<QPointF>()) {
            p.append(x.toPointF());
        } else {
            const QVariantMap m = x.toMap();
            p.append(QPointF(m.value(QStringLiteral("x")).toDouble(), m.value(QStringLiteral("y")).toDouble()));
        }
    }
    if (p.size() > 1 && p.first() == p.last())
        p.removeLast();
    return p;
}

// An edge's key, the same both ways round, its ends rounded to a hundredth
// of a unit: an edge two outlines share is inside the road.
QString edgeKey(QPointF a, QPointF b)
{
    auto pt = [](QPointF p) {
        return QStringLiteral("%1,%2").arg(std::lround(p.x() * 100)).arg(std::lround(p.y() * 100));
    };
    const QString s = pt(a), t = pt(b);
    return s < t ? s + QLatin1Char(';') + t : t + QLatin1Char(';') + s;
}

} // namespace

TrackGeometry::TrackGeometry(QQuick3DObject *parent)
    : QQuick3DGeometry(parent)
{
    rebuild();
}

void TrackGeometry::setOutlines(const QVariantList &outlines)
{
    m_outlines = outlines;
    rebuild();
    emit outlinesChanged();
}

void TrackGeometry::setHeight(qreal height)
{
    if (qFuzzyCompare(height, m_height))
        return;
    m_height = height;
    rebuild();
    emit heightChanged();
}

void TrackGeometry::setPart(Part part)
{
    if (part == m_part)
        return;
    m_part = part;
    rebuild();
    emit partChanged();
}

void TrackGeometry::setUvRect(const QRectF &rect)
{
    if (rect == m_uvRect)
        return;
    m_uvRect = rect;
    rebuild();
    emit uvRectChanged();
}

void TrackGeometry::rebuild()
{
    clear();
    QList<QList<QPointF>> polygons;
    for (const QVariant &v : std::as_const(m_outlines)) {
        QList<QPointF> p = toPolygon(v);
        if (p.size() < 3)
            continue;
        // Counter-clockwise as the board is seen from above: with y down
        // the board, that is a negative signed area.
        if (signedArea(p) > 0)
            std::reverse(p.begin(), p.end());
        polygons.append(p);
    }

    const float h = float(m_height);
    QList<Vertex> v;
    if (m_part == Part::Top) {
        const QRectF &r = m_uvRect;
        auto vertex = [&](QPointF p) {
            // The texture's top row is the board's top edge.
            const float u = r.width() > 0 ? float((p.x() - r.x()) / r.width()) : 0;
            const float w = r.height() > 0 ? float(1 - (p.y() - r.y()) / r.height()) : 0;
            return Vertex{{float(p.x()), h, float(p.y())}, {0, 1, 0}, {u, w}};
        };
        for (const QList<QPointF> &p : std::as_const(polygons)) {
            // Triangulated with y up (mirrored), where the outline turns
            // anticlockwise, then wound to face up.
            QList<QPointF> mirrored;
            for (const QPointF &q : p)
                mirrored.append(QPointF(q.x(), -q.y()));
            const QList<int> tris = triangulate(mirrored);
            for (qsizetype t = 0; t + 2 < tris.size(); t += 3)
                v << vertex(p[tris[t]]) << vertex(p[tris[t + 2]]) << vertex(p[tris[t + 1]]);
        }
    } else {
        QHash<QString, int> uses;
        for (const QList<QPointF> &p : std::as_const(polygons)) {
            for (qsizetype i = 0; i < p.size(); ++i)
                ++uses[edgeKey(p[i], p[(i + 1) % p.size()])];
        }
        for (const QList<QPointF> &p : std::as_const(polygons)) {
            for (qsizetype i = 0; i < p.size(); ++i) {
                const QPointF a = p[i], b = p[(i + 1) % p.size()];
                if (uses.value(edgeKey(a, b)) > 1)
                    continue;
                const QPointF d = b - a;
                const double len = std::hypot(d.x(), d.y());
                if (len < 1e-6)
                    continue;
                // Outward: to the right of the edge seen from above with
                // y down the board, for this winding.
                QVector3D n(float(-d.y() / len), 0, float(d.x() / len));
                const QVector3D a0(float(a.x()), 0, float(a.y())), a1(float(a.x()), h, float(a.y()));
                const QVector3D b0(float(b.x()), 0, float(b.y())), b1(float(b.x()), h, float(b.y()));
                const Vertex va0{a0, n, {0, 0}}, va1{a1, n, {0, 1}}, vb0{b0, n, {1, 0}}, vb1{b1, n, {1, 1}};
                // Both windings: which one faces out is cheaper to make
                // sure of than to work out for every square.
                v << va0 << vb0 << vb1 << va0 << vb1 << va1;
                const QVector3D m = -n;
                v << Vertex{a0, m, {0, 0}} << Vertex{b1, m, {1, 1}} << Vertex{b0, m, {1, 0}}
                  << Vertex{a0, m, {0, 0}} << Vertex{a1, m, {0, 1}} << Vertex{b1, m, {1, 1}};
            }
        }
    }

    QByteArray data(v.size() * qsizetype(sizeof(Vertex)), Qt::Uninitialized);
    if (!v.isEmpty())
        std::memcpy(data.data(), v.constData(), data.size());
    QVector3D lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
    for (const Vertex &x : std::as_const(v)) {
        lo = QVector3D(std::min(lo.x(), x.position.x()), std::min(lo.y(), x.position.y()), std::min(lo.z(), x.position.z()));
        hi = QVector3D(std::max(hi.x(), x.position.x()), std::max(hi.y(), x.position.y()), std::max(hi.z(), x.position.z()));
    }
    if (v.isEmpty())
        lo = hi = QVector3D();
    setVertexData(data);
    setStride(sizeof(Vertex));
    setBounds(lo, hi);
    setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
    addAttribute(QQuick3DGeometry::Attribute::PositionSemantic, 0, QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::NormalSemantic, sizeof(QVector3D), QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::TexCoord0Semantic, 2 * sizeof(QVector3D), QQuick3DGeometry::Attribute::F32Type);
    update();
}
