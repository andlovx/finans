// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "extrudedgeometry.h"

#include <QVector3D>

#include <algorithm>
#include <cmath>

namespace {

struct Vertex
{
    QVector3D position;
    QVector3D normal;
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

// Ear clipping of a simple counter-clockwise polygon: index triples.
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
                continue; // reflex corner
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
            break; // not simple: give up on the rest
    }
    if (left.size() == 3)
        out << left[0] << left[1] << left[2];
    return out;
}

QPointF unit(QPointF v)
{
    const double l = std::hypot(v.x(), v.y());
    return l > 0 ? v / l : QPointF();
}

// Outward normal of the edge from a to b, for a counter-clockwise outline.
QPointF edgeNormal(QPointF a, QPointF b)
{
    const QPointF d = unit(b - a);
    return QPointF(d.y(), -d.x());
}

} // namespace

ExtrudedGeometry::ExtrudedGeometry(QQuick3DObject *parent)
    : QQuick3DGeometry(parent)
{
    rebuild();
}

void ExtrudedGeometry::setOutline(const QList<QPointF> &outline)
{
    if (outline == m_outline)
        return;
    m_outline = outline;
    rebuild();
    emit outlineChanged();
}

void ExtrudedGeometry::setDepth(qreal depth)
{
    if (qFuzzyCompare(depth, m_depth))
        return;
    m_depth = depth;
    rebuild();
    emit depthChanged();
}

void ExtrudedGeometry::setBevel(qreal bevel)
{
    if (qFuzzyCompare(bevel, m_bevel))
        return;
    m_bevel = bevel;
    rebuild();
    emit bevelChanged();
}

void ExtrudedGeometry::setTaper(qreal taper)
{
    if (qFuzzyCompare(taper, m_taper))
        return;
    m_taper = taper;
    rebuild();
    emit taperChanged();
}

void ExtrudedGeometry::rebuild()
{
    clear();
    QList<QPointF> p = m_outline;
    // Drop a closing point that repeats the first.
    if (p.size() > 1 && p.first() == p.last())
        p.removeLast();
    if (p.size() < 3) {
        update();
        return;
    }
    if (signedArea(p) < 0)
        std::reverse(p.begin(), p.end());
    const qsizetype n = p.size();
    const double half = m_depth / 2;
    const double b = std::clamp<double>(m_bevel, 0, half * 0.9);

    // Per corner: the normals of the edges before and after it, and whether
    // the sides are smooth across it (a gentle bend) or keep a hard edge.
    QList<QPointF> before(n), after(n), smooth(n);
    QList<bool> soft(n);
    QList<QPointF> inset(n);
    for (qsizetype i = 0; i < n; ++i) {
        const QPointF prev = p[(i + n - 1) % n];
        const QPointF next = p[(i + 1) % n];
        before[i] = edgeNormal(prev, p[i]);
        after[i] = edgeNormal(p[i], next);
        const double cosAngle = before[i].x() * after[i].x() + before[i].y() * after[i].y();
        soft[i] = cosAngle > std::cos(50 * M_PI / 180);
        smooth[i] = unit(before[i] + after[i]);
        // The cap's outline, moved in by the bevel along the corner's mitre.
        const double mitre = std::max(0.5, 1 + cosAngle) / 2;
        inset[i] = p[i] - smooth[i] * (b / std::sqrt(2 * mitre));
    }

    QList<Vertex> v;
    auto quad = [&v](const Vertex &a, const Vertex &b2, const Vertex &c, const Vertex &d) {
        v << a << b2 << c << a << c << d;
    };
    auto sideNormal = [&](qsizetype i, bool leaving) {
        if (soft[i])
            return smooth[i];
        return leaving ? after[i] : before[i];
    };
    for (qsizetype i = 0; i < n; ++i) {
        const qsizetype j = (i + 1) % n;
        const QPointF ni = sideNormal(i, true);
        const QPointF nj = sideNormal(j, false);
        const QVector3D si(ni.x(), ni.y(), 0), sj(nj.x(), nj.y(), 0);
        // Side wall between the two bevels.
        const QVector3D pi0(p[i].x(), p[i].y(), -half + b), pi1(p[i].x(), p[i].y(), half - b);
        const QVector3D pj0(p[j].x(), p[j].y(), -half + b), pj1(p[j].x(), p[j].y(), half - b);
        quad({pi0, si}, {pj0, sj}, {pj1, sj}, {pi1, si});
        // Front bevel (z > 0) and back bevel (z < 0).
        const QVector3D fi(inset[i].x(), inset[i].y(), half), fj(inset[j].x(), inset[j].y(), half);
        const QVector3D bi(inset[i].x(), inset[i].y(), -half), bj(inset[j].x(), inset[j].y(), -half);
        const QVector3D fni = (si + QVector3D(0, 0, 1)).normalized(), fnj = (sj + QVector3D(0, 0, 1)).normalized();
        const QVector3D bni = (si + QVector3D(0, 0, -1)).normalized(), bnj = (sj + QVector3D(0, 0, -1)).normalized();
        quad({pi1, fni}, {pj1, fnj}, {fj, fnj}, {fi, fni});
        quad({bi, bni}, {bj, bnj}, {pj0, bnj}, {pi0, bni});
    }
    // The two flat caps.
    const QList<int> tris = triangulate(inset);
    for (qsizetype t = 0; t + 2 < tris.size(); t += 3) {
        const QPointF a = inset[tris[t]], c1 = inset[tris[t + 1]], c2 = inset[tris[t + 2]];
        v << Vertex{{float(a.x()), float(a.y()), float(half)}, {0, 0, 1}}
          << Vertex{{float(c1.x()), float(c1.y()), float(half)}, {0, 0, 1}}
          << Vertex{{float(c2.x()), float(c2.y()), float(half)}, {0, 0, 1}};
        v << Vertex{{float(a.x()), float(a.y()), float(-half)}, {0, 0, -1}}
          << Vertex{{float(c2.x()), float(c2.y()), float(-half)}, {0, 0, -1}}
          << Vertex{{float(c1.x()), float(c1.y()), float(-half)}, {0, 0, -1}};
    }

    // The taper: shrink each point towards the z axis, the more the further
    // back it is, and lean the side normals to match the sloping sides.
    if (m_taper != 1 && m_depth > 0) {
        const float slope = float((1 - m_taper) / m_depth);
        for (Vertex &x : v) {
            const QVector3D &q = x.position;
            QVector3D &nrm = x.normal;
            nrm.setZ(nrm.z() - slope * (q.x() * nrm.x() + q.y() * nrm.y()));
            nrm.normalize();
            const float s = float(m_taper) + slope * float(q.z() + half);
            x.position = QVector3D(q.x() * s, q.y() * s, q.z());
        }
    }

    QByteArray data(v.size() * qsizetype(sizeof(Vertex)), Qt::Uninitialized);
    std::memcpy(data.data(), v.constData(), data.size());
    QVector3D lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
    for (const Vertex &x : std::as_const(v)) {
        lo = QVector3D(std::min(lo.x(), x.position.x()), std::min(lo.y(), x.position.y()), std::min(lo.z(), x.position.z()));
        hi = QVector3D(std::max(hi.x(), x.position.x()), std::max(hi.y(), x.position.y()), std::max(hi.z(), x.position.z()));
    }
    setVertexData(data);
    setStride(sizeof(Vertex));
    setBounds(lo, hi);
    setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
    addAttribute(QQuick3DGeometry::Attribute::PositionSemantic, 0, QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::NormalSemantic, sizeof(QVector3D), QQuick3DGeometry::Attribute::F32Type);
    update();
}
