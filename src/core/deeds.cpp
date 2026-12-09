// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/deeds.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace finans {

namespace {

std::optional<Money> optMoney(const QJsonValue &v)
{
    if (v.isDouble())
        return v.toInteger();
    return std::nullopt;
}

// Reads {"plain": x, "built": y}; null or missing gives nullopt. Traffic and
// amusement places use "unowned"/"owned" for the same pair.
std::optional<DeedAmounts> amounts(const QJsonValue &v, const QString &first = QStringLiteral("plain"),
                                   const QString &second = QStringLiteral("built"))
{
    if (!v.isObject())
        return std::nullopt;
    const QJsonObject o = v.toObject();
    return DeedAmounts{optMoney(o.value(first)), optMoney(o.value(second))};
}

} // namespace

const Deed *Deeds::forSquare(int square) const
{
    for (const Deed &d : deeds) {
        if (d.squares.size() == 1 && d.squares.first() == square)
            return &d;
    }
    return nullptr;
}

const Deed *Deeds::byId(const QString &id) const
{
    for (const Deed &d : deeds) {
        if (d.id == id)
            return &d;
    }
    return nullptr;
}

const Deed *Deeds::ofKind(const QString &kind) const
{
    for (const Deed &d : deeds) {
        if (d.kind == kind)
            return &d;
    }
    return nullptr;
}

Deeds Deeds::fromJson(const QByteArray &json, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("deeds: invalid JSON: %1").arg(pe.errorString());
        return {};
    }
    Deeds result;
    for (const QJsonValue &v : doc.object().value(QStringLiteral("deeds")).toArray()) {
        const QJsonObject o = v.toObject();
        Deed d;
        d.id = o.value(QStringLiteral("id")).toString();
        if (o.contains(QStringLiteral("squares"))) {
            for (const QJsonValue &s : o.value(QStringLiteral("squares")).toArray())
                d.squares.append(s.toInt());
        } else {
            d.squares.append(o.value(QStringLiteral("square")).toInt());
        }
        d.kind = o.value(QStringLiteral("kind")).toString();
        d.nameSv = o.value(QStringLiteral("sv")).toString();
        d.nameEn = o.value(QStringLiteral("en")).toString(d.nameSv);
        d.price = optMoney(o.value(QStringLiteral("price")));
        d.building = o.value(QStringLiteral("building")).toString();
        d.buildCost = o.value(QStringLiteral("buildCost")).toInteger();
        d.rent = amounts(o.value(QStringLiteral("rent")));
        d.loan = amounts(o.value(QStringLiteral("loan")));
        d.buyBack = amounts(o.value(QStringLiteral("buyBack")));
        d.ticket = amounts(o.value(QStringLiteral("ticket")), QStringLiteral("unowned"), QStringLiteral("owned"));
        d.entrance = amounts(o.value(QStringLiteral("entrance")), QStringLiteral("unowned"), QStringLiteral("owned"));
        const QJsonObject move = o.value(QStringLiteral("move")).toObject();
        d.addSteps = move.value(QStringLiteral("addSteps")).toInt();
        d.addOrSubtract = move.value(QStringLiteral("addOrSubtract")).toInt();
        d.jumpTo = move.value(QStringLiteral("jumpTo")).toInt();
        d.inheritanceTax = o.value(QStringLiteral("inheritanceTax")).toInteger();
        d.permit = o.value(QStringLiteral("permit")).toString();
        d.requiresStock = o.value(QStringLiteral("requiresStock")).toString();
        d.shortcutTo = o.value(QStringLiteral("shortcut")).toObject().value(QStringLiteral("to")).toInt();
        d.textSv = o.value(QStringLiteral("textSv")).toString();
        d.textEn = o.value(QStringLiteral("textEn")).toString(d.textSv);
        result.deeds.append(d);
    }
    return result;
}

Deeds Deeds::loadDefault(QString *error)
{
    QFile f(QStringLiteral(":/finans/data/deeds.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("deeds: cannot open %1").arg(f.fileName());
        return {};
    }
    return fromJson(f.readAll(), error);
}

} // namespace finans
