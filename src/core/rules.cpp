// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/rules.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

namespace finans {

QList<int> Rules::defaultBuySquares()
{
    QList<int> squares{30};
    for (int n = 44; n <= 60; ++n)
        squares.append(n);
    return squares;
}

QJsonObject Rules::toJson() const
{
    QJsonArray buy;
    for (int n : buySquares)
        buy.append(n);
    QJsonArray prizes;
    for (Money m : smallDrawPrizes)
        prizes.append(m);
    QJsonObject supply;
    for (auto it = buildingSupply.cbegin(); it != buildingSupply.cend(); ++it)
        supply.insert(it.key(), it.value());
    QJsonObject vehicleMap;
    for (auto it = vehicles.cbegin(); it != vehicles.cend(); ++it)
        vehicleMap.insert(it.key(), it.value());
    return {
        {QStringLiteral("diceCount"), diceCount},
        {QStringLiteral("minPlayers"), minPlayers},
        {QStringLiteral("maxPlayers"), maxPlayers},
        {QStringLiteral("startCash"), startCash},
        {QStringLiteral("stopAtStart"), stopAtStart},
        {QStringLiteral("lapBeforeCards"), lapBeforeCards},
        {QStringLiteral("drawLots"), drawLots},
        {QStringLiteral("maxMoveChain"), maxMoveChain},
        {QStringLiteral("buySquares"), buy},
        {QStringLiteral("buildingSupply"), supply},
        {QStringLiteral("shareDiscountPercent"), shareDiscountPercent},
        {QStringLiteral("bankEntrySquare"), bankEntrySquare},
        {QStringLiteral("gratuityPerPip"), gratuityPerPip},
        {QStringLiteral("interestPercent"), interestPercent},
        {QStringLiteral("smallDrawPrizes"), prizes},
        {QStringLiteral("vehicles"), vehicleMap},
        {QStringLiteral("cartel"), cartel},
        {QStringLiteral("cartelSalary"), cartelSalary},
        {QStringLiteral("cartelLaps"), cartelLaps},
    };
}

Rules Rules::fromJson(const QJsonObject &o)
{
    Rules r;
    r.diceCount = qBound(1, o.value(QStringLiteral("diceCount")).toInt(r.diceCount), 2);
    r.minPlayers = o.value(QStringLiteral("minPlayers")).toInt(r.minPlayers);
    r.maxPlayers = o.value(QStringLiteral("maxPlayers")).toInt(r.maxPlayers);
    r.startCash = o.value(QStringLiteral("startCash")).toInteger(r.startCash);
    r.stopAtStart = o.value(QStringLiteral("stopAtStart")).toBool(r.stopAtStart);
    r.lapBeforeCards = o.value(QStringLiteral("lapBeforeCards")).toBool(r.lapBeforeCards);
    r.drawLots = o.value(QStringLiteral("drawLots")).toBool(r.drawLots);
    r.maxMoveChain = o.value(QStringLiteral("maxMoveChain")).toInt(r.maxMoveChain);
    if (const QJsonValue v = o.value(QStringLiteral("buySquares")); v.isArray()) {
        r.buySquares.clear();
        for (const QJsonValue &n : v.toArray())
            r.buySquares.append(n.toInt());
    }
    const QJsonObject supply = o.value(QStringLiteral("buildingSupply")).toObject();
    for (auto it = supply.begin(); it != supply.end(); ++it)
        r.buildingSupply.insert(it.key(), it.value().toInt());
    r.shareDiscountPercent = o.value(QStringLiteral("shareDiscountPercent")).toInt(r.shareDiscountPercent);
    r.bankEntrySquare = o.value(QStringLiteral("bankEntrySquare")).toInt(r.bankEntrySquare);
    r.gratuityPerPip = o.value(QStringLiteral("gratuityPerPip")).toInteger(r.gratuityPerPip);
    r.interestPercent = o.value(QStringLiteral("interestPercent")).toInt(r.interestPercent);
    if (const QJsonValue v = o.value(QStringLiteral("smallDrawPrizes")); v.isArray()) {
        r.smallDrawPrizes.clear();
        for (const QJsonValue &m : v.toArray())
            r.smallDrawPrizes.append(m.toInteger());
    }
    r.cartel = o.value(QStringLiteral("cartel")).toBool(r.cartel);
    r.cartelSalary = o.value(QStringLiteral("cartelSalary")).toInteger(r.cartelSalary);
    r.cartelLaps = o.value(QStringLiteral("cartelLaps")).toInt(r.cartelLaps);
    if (const QJsonValue v = o.value(QStringLiteral("vehicles")); v.isObject()) {
        r.vehicles.clear();
        const QJsonObject vehicleMap = v.toObject();
        for (auto it = vehicleMap.begin(); it != vehicleMap.end(); ++it)
            r.vehicles.insert(it.key(), it.value().toInt());
    }
    return r;
}

Rules Rules::loadDefault()
{
    QFile f(QStringLiteral(":/finans/data/rules.json"));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return fromJson(QJsonDocument::fromJson(f.readAll()).object());
}

} // namespace finans
