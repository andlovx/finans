// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/board.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace finans {

namespace {
void setError(QString *error, const QString &msg)
{
    if (error)
        *error = msg;
}
} // namespace

Board Board::fromJson(const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        setError(error, QStringLiteral("board: invalid JSON: %1").arg(pe.errorString()));
        return {};
    }

    Board board;
    const QJsonArray arr = doc.object().value(QStringLiteral("squares")).toArray();
    for (qsizetype i = 0; i < arr.size(); ++i) {
        const QJsonObject o = arr.at(i).toObject();
        Square s;
        s.number = o.value(QStringLiteral("n")).toInt();
        if (s.number != i + 1) {
            setError(error, QStringLiteral("board: square %1 is out of order").arg(i + 1));
            return {};
        }
        bool ok = false;
        s.type = squareTypeFromString(o.value(QStringLiteral("type")).toString(), &ok);
        if (!ok) {
            setError(error, QStringLiteral("board: square %1 has unknown type '%2'")
                                .arg(s.number)
                                .arg(o.value(QStringLiteral("type")).toString()));
            return {};
        }
        s.kind = propertyKindFromString(o.value(QStringLiteral("kind")).toString());
        s.group = o.value(QStringLiteral("group")).toString();
        s.price = o.value(QStringLiteral("price")).toInteger();
        s.target = o.value(QStringLiteral("target")).toInt();
        s.thenMoveTo = o.value(QStringLiteral("thenMoveTo")).toInt();
        s.direction = moveDirectionFromString(o.value(QStringLiteral("direction")).toString(QStringLiteral("forward")));
        s.skipTurns = o.value(QStringLiteral("skipTurns")).toInt();
        s.threshold = o.value(QStringLiteral("threshold")).toInteger();
        s.percent = o.value(QStringLiteral("percent")).toInt();
        s.stockPercent = o.value(QStringLiteral("stockPercent")).toInt();
        s.permit = o.value(QStringLiteral("permit")).toString();
        s.verified = !o.value(QStringLiteral("unverified")).toBool(false);
        board.m_squares.append(s);
    }

    for (const Square &s : std::as_const(board.m_squares)) {
        const int t = s.target ? s.target : s.thenMoveTo;
        if (t < 0 || t > board.size()) {
            setError(error, QStringLiteral("board: square %1 targets missing square %2").arg(s.number).arg(t));
            return {};
        }
    }
    if (board.m_squares.isEmpty())
        setError(error, QStringLiteral("board: no squares"));
    return board;
}

Board Board::loadDefault(QString *error)
{
    QFile f(QStringLiteral(":/finans/data/board.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("board: cannot open %1").arg(f.fileName()));
        return {};
    }
    Board b = fromJson(f.readAll(), error);
    for (Square &s : b.m_squares) {
        s.name = LocalText::load(QStringLiteral("squares"), QString::number(s.number), QStringLiteral("name"));
        s.note = LocalText::load(QStringLiteral("squares"), QString::number(s.number), QStringLiteral("note"));
    }
    return b;
}

const Square &Board::square(int number) const
{
    Q_ASSERT(number >= 1 && number <= size());
    return m_squares.at(number - 1);
}

int Board::firstOfType(SquareType type) const
{
    for (const Square &s : m_squares) {
        if (s.type == type)
            return s.number;
    }
    return 0;
}

int Board::next(int number) const
{
    return number >= size() ? 1 : number + 1;
}

int Board::previous(int number) const
{
    return number <= 1 ? size() : number - 1;
}

QList<int> Board::forwardPath(int from, int steps, bool stopAtStart) const
{
    QList<int> path;
    int pos = from;
    for (int i = 0; i < steps; ++i) {
        pos = next(pos);
        path.append(pos);
        if (stopAtStart && pos == 1)
            break;
    }
    return path;
}

QList<int> Board::pathTo(int from, int to, MoveDirection direction) const
{
    if (from == to || direction == MoveDirection::Jump)
        return {to};
    QList<int> path;
    int pos = from;
    for (int guard = 0; guard < size() && pos != to; ++guard) {
        pos = direction == MoveDirection::Back ? previous(pos) : next(pos);
        path.append(pos);
    }
    return path;
}

} // namespace finans
