#include "boardlayout.h"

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

SquareGeometry arcSquare(int number, qreal cx, qreal cy, qreal r0, qreal r1, qreal a0, qreal a1)
{
    SquareGeometry g;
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
    g.bounds = QPolygonF(g.polygon).boundingRect();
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
        const int count = to - from + 1;

        for (int i = 0; i < count; ++i) {
            const int n = from + i;
            if (n < 1 || n > squareCount)
                continue;
            SquareGeometry g;
            if (shape == QLatin1StringView("row")) {
                const qreal x = seg.value(QStringLiteral("x")).toDouble() + i * seg.value(QStringLiteral("dx")).toDouble();
                const qreal y = seg.value(QStringLiteral("y")).toDouble() + i * seg.value(QStringLiteral("dy")).toDouble();
                g = rectSquare(n, QRectF(x, y, seg.value(QStringLiteral("w")).toDouble(), seg.value(QStringLiteral("h")).toDouble()), rotation);
            } else if (shape == QLatin1StringView("rects")) {
                const QJsonArray r = seg.value(QStringLiteral("rects")).toArray().at(i).toArray();
                const qreal rot = r.size() > 4 ? r.at(4).toDouble() : rotation;
                g = rectSquare(n, QRectF(r.at(0).toDouble(), r.at(1).toDouble(), r.at(2).toDouble(), r.at(3).toDouble()), rot);
            } else if (shape == QLatin1StringView("arc")) {
                const qreal a0 = seg.value(QStringLiteral("a0")).toDouble();
                const qreal a1 = seg.value(QStringLiteral("a1")).toDouble();
                const qreal step = (a1 - a0) / count;
                g = arcSquare(n, seg.value(QStringLiteral("cx")).toDouble(), seg.value(QStringLiteral("cy")).toDouble(),
                              seg.value(QStringLiteral("r0")).toDouble(), seg.value(QStringLiteral("r1")).toDouble(),
                              a0 + step * i, a0 + step * (i + 1));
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
