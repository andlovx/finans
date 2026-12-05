#include "core/rules.h"

#include <QFile>
#include <QJsonDocument>

namespace finans {

QJsonObject Rules::toJson() const
{
    return {
        {QStringLiteral("diceCount"), diceCount},
        {QStringLiteral("minPlayers"), minPlayers},
        {QStringLiteral("maxPlayers"), maxPlayers},
        {QStringLiteral("startCash"), startCash},
        {QStringLiteral("stopAtStart"), stopAtStart},
        {QStringLiteral("lapBeforeCards"), lapBeforeCards},
        {QStringLiteral("rentPercent"), rentPercent},
        {QStringLiteral("maxMoveChain"), maxMoveChain},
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
    r.rentPercent = o.value(QStringLiteral("rentPercent")).toInt(r.rentPercent);
    r.maxMoveChain = o.value(QStringLiteral("maxMoveChain")).toInt(r.maxMoveChain);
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
