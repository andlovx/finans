#include "boardlayout.h"

#include <cmath>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPolygonF>
#include <QtMath>

namespace {

SquareGeometry rectSquare(int number, const QRectF &r, qreal rotation)
{
    SquareGeometry g;
    g.number = number;
    g.polygon = {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()};
    g.labelCenter = r.center();
    const bool vertical = qAbs(qAbs(rotation) - 90) < 1;
    g.labelSize = vertical ? QSizeF(r.height(), r.width()) : r.size();
    g.labelRotation = rotation;
    g.anchor = r.center();
    g.bounds = r;
    return g;
}

QPointF polar(qreal cx, qreal cy, qreal r, qreal deg)
{
    const qreal a = qDegreesToRadians(deg);
    return {cx + r * qCos(a), cy + r * qSin(a)};
}

// How the number strip ends at a square: the first square of a run has a
// notched tail, the last an arrowhead pointing the way the players go.
struct StripEnds {
    bool first = false;
    bool last = false;
};

// Cuts the strip off one side of a rectangular square. `dir` is the way the
// players move along the run.
SquareGeometry rectSquareWithStrip(int number, const QRectF &r, qreal rotation, const QString &side, qreal t,
                                   QPointF dir, StripEnds ends)
{
    QRectF body = r;
    QRectF s = r;
    if (side == QLatin1StringView("top")) {
        s.setHeight(t);
        body.setTop(r.top() + t);
    } else if (side == QLatin1StringView("bottom")) {
        s.setTop(r.bottom() - t);
        body.setBottom(r.bottom() - t);
    } else if (side == QLatin1StringView("left")) {
        s.setWidth(t);
        body.setLeft(r.left() + t);
    } else if (side == QLatin1StringView("right")) {
        s.setLeft(r.right() - t);
        body.setRight(r.right() - t);
    } else {
        return rectSquare(number, r, rotation);
    }
    SquareGeometry g = rectSquare(number, body, rotation);
    g.bounds = r;

    // Work along (u) and across (v) the run.
    const QPointF perp(-dir.y(), dir.x());
    auto dot = [](QPointF a, QPointF b) { return a.x() * b.x() + a.y() * b.y(); };
    const QList<QPointF> corners{s.topLeft(), s.topRight(), s.bottomRight(), s.bottomLeft()};
    qreal u0 = 1e9, u1 = -1e9, v0 = 1e9, v1 = -1e9;
    for (const QPointF &c : corners) {
        u0 = qMin(u0, dot(c, dir));
        u1 = qMax(u1, dot(c, dir));
        v0 = qMin(v0, dot(c, perp));
        v1 = qMax(v1, dot(c, perp));
    }
    auto at = [&](qreal u, qreal v) { return dir * u + perp * v; };
    const qreal vm = (v0 + v1) / 2;
    const qreal d = t * 0.55;
    g.strip.append(at(u0, v0));
    if (ends.last)
        g.strip << at(u1 - d, v0) << at(u1, vm) << at(u1 - d, v1);
    else
        g.strip << at(u1, v0) << at(u1, v1);
    g.strip.append(at(u0, v1));
    if (ends.first)
        g.strip.append(at(u0 + d, vm));
    g.numberCenter = at((u0 + u1) / 2 + (ends.first ? d / 3 : 0) - (ends.last ? d / 3 : 0), vm);
    g.numberRotation = qAbs(dir.y()) > qAbs(dir.x()) ? -90 : 0;
    g.numberSize = t;
    return g;
}

SquareGeometry arcSquare(int number, qreal cx, qreal cy, qreal r0, qreal r1, qreal a0, qreal a1, qreal t = 0,
                         StripEnds ends = {})
{
    SquareGeometry g;
    if (t > 0) {
        // The strip runs along the inside of the arc, next to the bank.
        const qreal rs = r0 + t;
        const qreal rm = r0 + t / 2;
        const qreal sign = a1 > a0 ? 1 : -1;
        const qreal d = qRadiansToDegrees(t * 0.55 / rm) * sign;
        const qreal e0 = a0;
        const qreal e1 = ends.last ? a1 - d : a1;
        constexpr int steps = 8;
        for (int i = 0; i <= steps; ++i)
            g.strip.append(polar(cx, cy, rs, e0 + (e1 - e0) * i / steps));
        if (ends.last)
            g.strip.append(polar(cx, cy, rm, a1));
        for (int i = steps; i >= 0; --i)
            g.strip.append(polar(cx, cy, r0, e0 + (e1 - e0) * i / steps));
        if (ends.first)
            g.strip.append(polar(cx, cy, rm, a0 + d));
        const qreal mid = (a0 + a1) / 2 + (ends.first ? d / 3 : 0) - (ends.last ? d / 3 : 0);
        g.numberCenter = polar(cx, cy, rm, mid);
        g.numberRotation = (a0 + a1) / 2 + 90; // the top of the figures points away from the bank
        g.numberSize = t;
        r0 = rs;
    }
    g.number = number;
    g.arc = true;
    constexpr int steps = 8;
    for (int i = 0; i <= steps; ++i)
        g.polygon.append(polar(cx, cy, r1, a0 + (a1 - a0) * i / steps));
    for (int i = steps; i >= 0; --i)
        g.polygon.append(polar(cx, cy, r0, a0 + (a1 - a0) * i / steps));
    const qreal mid = (a0 + a1) / 2;
    const qreal rm = (r0 + r1) / 2;
    g.labelCenter = polar(cx, cy, rm, mid);
    const qreal chord = 2 * rm * qSin(qDegreesToRadians(qAbs(a1 - a0) / 2));
    g.labelSize = QSizeF(r1 - r0, chord);
    // Text runs radially, reading towards the bank in the middle.
    g.labelRotation = mid - 180;
    g.anchor = polar(cx, cy, r0 + (r1 - r0) * 0.62, mid);
    g.bounds = QPolygonF(g.polygon).boundingRect().united(QPolygonF(g.strip).boundingRect());
    return g;
}

} // namespace

BoardLayout BoardLayout::load(const QString &path, int squareCount, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("layout: cannot open %1").arg(path);
        return {};
    }
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    BoardLayout layout;
    QList<SquareGeometry> squares(squareCount);

    for (const QJsonValue &sv : root.value(QStringLiteral("segments")).toArray()) {
        const QJsonObject seg = sv.toObject();
        const int from = seg.value(QStringLiteral("from")).toInt();
        const int to = seg.value(QStringLiteral("to")).toInt();
        const QString shape = seg.value(QStringLiteral("shape")).toString();
        const qreal rotation = seg.value(QStringLiteral("labelRotation")).toDouble();
        const QString strip = seg.value(QStringLiteral("strip")).toString();
        const qreal stripSize = seg.value(QStringLiteral("stripSize")).toDouble(20);
        const int count = to - from + 1;

        QList<QRectF> rects;
        if (shape == QLatin1StringView("row")) {
            for (int i = 0; i < count; ++i) {
                rects.append(QRectF(seg.value(QStringLiteral("x")).toDouble() + i * seg.value(QStringLiteral("dx")).toDouble(),
                                    seg.value(QStringLiteral("y")).toDouble() + i * seg.value(QStringLiteral("dy")).toDouble(),
                                    seg.value(QStringLiteral("w")).toDouble(), seg.value(QStringLiteral("h")).toDouble()));
            }
        } else if (shape == QLatin1StringView("rects")) {
            for (const QJsonValue &v : seg.value(QStringLiteral("rects")).toArray()) {
                const QJsonArray r = v.toArray();
                rects.append(QRectF(r.at(0).toDouble(), r.at(1).toDouble(), r.at(2).toDouble(), r.at(3).toDouble()));
            }
        }
        // The way the players move along the run.
        QPointF dir(1, 0);
        if (rects.size() > 1) {
            const QPointF step = rects.at(1).center() - rects.at(0).center();
            const qreal len = std::hypot(step.x(), step.y());
            if (len > 0)
                dir = step / len;
        }

        for (int i = 0; i < count; ++i) {
            const int n = from + i;
            if (n < 1 || n > squareCount)
                continue;
            const StripEnds ends{i == 0, i == count - 1};
            SquareGeometry g;
            if (i < rects.size()) {
                const QJsonArray r = shape == QLatin1StringView("rects") ? seg.value(QStringLiteral("rects")).toArray().at(i).toArray()
                                                                         : QJsonArray();
                const qreal rot = r.size() > 4 ? r.at(4).toDouble() : rotation;
                g = strip.isEmpty() ? rectSquare(n, rects.at(i), rot)
                                    : rectSquareWithStrip(n, rects.at(i), rot, strip, stripSize, dir, ends);
            } else if (shape == QLatin1StringView("arc")) {
                const qreal a0 = seg.value(QStringLiteral("a0")).toDouble();
                const qreal a1 = seg.value(QStringLiteral("a1")).toDouble();
                const qreal step = (a1 - a0) / count;
                g = arcSquare(n, seg.value(QStringLiteral("cx")).toDouble(), seg.value(QStringLiteral("cy")).toDouble(),
                              seg.value(QStringLiteral("r0")).toDouble(), seg.value(QStringLiteral("r1")).toDouble(),
                              a0 + step * i, a0 + step * (i + 1), strip == QLatin1StringView("inner") ? stripSize : 0, ends);
            }
            squares[n - 1] = g;
        }
    }
    for (const SquareGeometry &g : std::as_const(squares)) {
        if (g.number == 0) {
            if (error)
                *error = QStringLiteral("layout: a square has no geometry");
            return {};
        }
    }
    layout.m_squares = squares;
    layout.m_extras = QVariantMap{
        {QStringLiteral("bank"), root.value(QStringLiteral("bank")).toObject().toVariantMap()},
        {QStringLiteral("decks"), root.value(QStringLiteral("decks")).toObject().toVariantMap()},
    };
    return layout;
}
