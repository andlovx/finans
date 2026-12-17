// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "boardlayout.h"

#include <algorithm>
#include <cmath>
#include <optional>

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

// The side of the (rotated) label box that faces `towards`, a direction on the board.
QString labelSide(QPointF towards, qreal labelRotation)
{
    const qreal a = qDegreesToRadians(-labelRotation);
    const qreal x = towards.x() * qCos(a) - towards.y() * qSin(a);
    const qreal y = towards.x() * qSin(a) + towards.y() * qCos(a);
    if (qAbs(x) > qAbs(y))
        return x > 0 ? QStringLiteral("right") : QStringLiteral("left");
    return y > 0 ? QStringLiteral("bottom") : QStringLiteral("top");
}

// Print on the arc stands with its top away from the bank, as on the
// original, so it is upside down on the lower half. `outward` is the angle
// from the bank.
qreal awayFromBank(qreal outward)
{
    qreal r = std::fmod(outward + 90, 360);
    if (r > 180)
        r -= 360;
    if (r <= -180)
        r += 360;
    return r;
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
    g.stripSide = labelSide(g.numberCenter - g.labelCenter, rotation);
    g.forwardSide = labelSide(dir, rotation);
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
        g.numberRotation = awayFromBank((a0 + a1) / 2);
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
    // The label box is the largest upright rectangle in the wedge: as wide as
    // the wedge is at the inner end of the box. Its lines run across the
    // wedge, along the ring, as on the original.
    const qreal len = r1 - r0;
    const qreal ra = r0 + len * 0.05;
    const qreal rb = r1 - len * 0.04;
    g.labelCenter = polar(cx, cy, (ra + rb) / 2, mid);
    const qreal chord = 2 * ra * qSin(qDegreesToRadians(qAbs(a1 - a0) / 2));
    g.labelSize = QSizeF(chord * 0.96, rb - ra);
    g.labelRotation = awayFromBank(mid);
    g.anchor = polar(cx, cy, r0 + (r1 - r0) * 0.62, mid);
    if (t > 0)
        g.stripSide = labelSide(g.numberCenter - g.labelCenter, g.labelRotation);
    // Along the arc, the way the angle runs from a0 to a1.
    const qreal m = qDegreesToRadians(mid);
    g.forwardSide = labelSide(QPointF(-qSin(m), qCos(m)) * (a1 > a0 ? 1 : -1), g.labelRotation);
    g.bounds = QPolygonF(g.polygon).boundingRect().united(QPolygonF(g.strip).boundingRect());
    return g;
}

// A straight run that joins the arc at `angle` and runs out to x = `toX`,
// like the bank's squares 44–46 before the arc and 57–60 after it. Its
// number strip carries on from the arc's, and the square next to the arc
// shares the arc square's slanted edge. `intoArc`: the players move from
// `toX` towards the arc (otherwise away from it). Squares are returned in
// playing order.
QList<SquareGeometry> straightAtArc(int first, int count, qreal cx, qreal cy, qreal r0, qreal r1, qreal t, qreal angle,
                                    qreal toX, bool intoArc, const QList<qreal> &rotations, bool runStarts, bool runEnds)
{
    const QPointF pi = polar(cx, cy, r0, angle);
    const QPointF ps = polar(cx, cy, r0 + t, angle);
    const QPointF po = polar(cx, cy, r1, angle);
    const qreal yi = pi.y(), ys = ps.y(), yo = po.y();
    const qreal ym = (yi + ys) / 2;
    const qreal w = (toX - pi.x()) / count;
    const qreal d = qAbs(ys - yi) * 0.55 * (w > 0 ? 1 : -1);
    const QPointF dir(((toX > pi.x()) == intoArc) ? -1 : 1, 0);

    QList<SquareGeometry> run;
    for (int j = 0; j < count; ++j) { // j = 0 is next to the arc
        const qreal x1 = pi.x() + (j + 1) * w;
        const QPointF li = j == 0 ? pi : QPointF(pi.x() + j * w, yi);
        const QPointF ls = j == 0 ? ps : QPointF(pi.x() + j * w, ys);
        const QPointF lo = j == 0 ? po : QPointF(pi.x() + j * w, yo);
        const bool far = j == count - 1;
        const qreal rotation = rotations.value(intoArc ? count - 1 - j : j); // given in playing order
        // The far end of the run: a notched tail where the run starts, an
        // arrowhead where it ends.
        const bool notch = far && intoArc && runStarts;
        const bool arrow = far && !intoArc && runEnds;

        const qreal inner = w > 0 ? qMax(ls.x(), lo.x()) : qMin(ls.x(), lo.x());
        const QRectF labelRect(QPointF(qMin(inner, x1), qMin(ys, yo)), QPointF(qMax(inner, x1), qMax(ys, yo)));
        SquareGeometry g = rectSquare(0, labelRect, rotation);
        g.polygon = {ls, lo, QPointF(x1, yo), QPointF(x1, ys)};
        g.strip = {li, ls};
        if (arrow)
            g.strip << QPointF(x1 - d, ys) << QPointF(x1, ym) << QPointF(x1 - d, yi);
        else
            g.strip << QPointF(x1, ys) << QPointF(x1, yi);
        if (notch) {
            g.strip.insert(3, QPointF(x1 - d, ym));
        }
        g.numberCenter = QPointF(((li.x() + ls.x()) / 2 + x1) / 2 - (notch || arrow ? d / 3 : 0), ym);
        g.numberRotation = yi < cy ? 0 : 180; // the top of the figures away from the bank
        g.numberSize = qAbs(ys - yi);
        g.stripSide = labelSide(g.numberCenter - g.labelCenter, rotation);
        g.forwardSide = labelSide(dir, rotation);
        QPolygonF all(g.polygon);
        all += QPolygonF(g.strip);
        g.bounds = all.boundingRect();
        run.append(g);
    }
    // Number in playing order: into the arc, the far square comes first.
    if (intoArc)
        std::reverse(run.begin(), run.end());
    for (int k = 0; k < run.size(); ++k)
        run[k].number = first + k;
    return run;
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
    QVariantList bankFloor;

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

        // Straight runs joined to an arc ("before" it and "after" it).
        const QJsonObject before = seg.value(QStringLiteral("before")).toObject();
        const QJsonObject after = seg.value(QStringLiteral("after")).toObject();
        if (shape == QLatin1StringView("arc") && strip == QLatin1StringView("inner")) {
            const qreal cx = seg.value(QStringLiteral("cx")).toDouble(), cy = seg.value(QStringLiteral("cy")).toDouble();
            const qreal r0 = seg.value(QStringLiteral("r0")).toDouble(), r1 = seg.value(QStringLiteral("r1")).toDouble();
            std::optional<QPointF> floorStart, floorEnd;
            for (const auto &[part, intoArc] : {std::pair{before, true}, std::pair{after, false}}) {
                if (part.isEmpty())
                    continue;
                const int pf = part.value(QStringLiteral("from")).toInt();
                const int pc = part.value(QStringLiteral("to")).toInt() - pf + 1;
                const qreal angle = seg.value(intoArc ? QStringLiteral("a0") : QStringLiteral("a1")).toDouble();
                QList<qreal> rotations;
                for (const QJsonValue &v : part.value(QStringLiteral("labelRotations")).toArray())
                    rotations.append(v.toDouble());
                const qreal toX = part.value(QStringLiteral("toX")).toDouble();
                const auto run = straightAtArc(pf, pc, cx, cy, r0, r1, stripSize, angle, toX, intoArc, rotations, true, true);
                if (intoArc)
                    floorStart = QPointF(toX, polar(cx, cy, r0, angle).y());
                else
                    floorEnd = QPointF(toX, polar(cx, cy, r0, angle).y());
                for (const SquareGeometry &g : run) {
                    if (g.number >= 1 && g.number <= squareCount)
                        squares[g.number - 1] = g;
                }
            }
            // The bank's floor: everything inside the number strip, out to
            // where the straight runs end.
            const qreal a0 = seg.value(QStringLiteral("a0")).toDouble(), a1 = seg.value(QStringLiteral("a1")).toDouble();
            constexpr int steps = 48;
            if (floorStart)
                bankFloor.append(*floorStart);
            for (int i = 0; i <= steps; ++i)
                bankFloor.append(polar(cx, cy, r0, a0 + (a1 - a0) * i / steps));
            if (floorEnd)
                bankFloor.append(*floorEnd);
        }

        for (int i = 0; i < count; ++i) {
            const int n = from + i;
            if (n < 1 || n > squareCount)
                continue;
            // A run joined on to another carries its strip on without a tail or arrowhead there.
            const StripEnds ends{i == 0 && before.isEmpty(), i == count - 1 && after.isEmpty()};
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
    const QJsonObject pictures = root.value(QStringLiteral("pictures")).toObject();
    for (auto it = pictures.begin(); it != pictures.end(); ++it) {
        const int n = it.key().toInt();
        if (n >= 1 && n <= squareCount)
            squares[n - 1].picture = it.value().toString();
    }
    layout.m_squares = squares;
    layout.m_extras = QVariantMap{
        {QStringLiteral("bank"), root.value(QStringLiteral("bank")).toObject().toVariantMap()},
        {QStringLiteral("bankFloor"), bankFloor}, // outline, as points
        {QStringLiteral("decks"), root.value(QStringLiteral("decks")).toObject().toVariantMap()},
        {QStringLiteral("note"), root.value(QStringLiteral("note")).toArray().toVariantList()},
        {QStringLiteral("leads"), root.value(QStringLiteral("leads")).toArray().toVariantList()}, // [x, y, w, h] each
        {QStringLiteral("signs"), root.value(QStringLiteral("signs")).toObject().toVariantMap()}, // square: [x, y]
    };
    return layout;
}
