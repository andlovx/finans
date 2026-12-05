#include "core/state.h"

#include <QJsonArray>

namespace finans {

namespace {
QJsonArray toArray(const QStringList &l)
{
    return QJsonArray::fromStringList(l);
}

QStringList toStringList(const QJsonValue &v)
{
    QStringList out;
    for (const QJsonValue &e : v.toArray())
        out.append(e.toString());
    return out;
}
} // namespace

QJsonObject Player::toJson() const
{
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("marker"), marker},
        {QStringLiteral("ai"), ai},
        {QStringLiteral("position"), position},
        {QStringLiteral("cash"), cash},
        {QStringLiteral("deposit"), deposit},
        {QStringLiteral("skipTurns"), skipTurns},
        {QStringLiteral("laps"), laps},
        {QStringLiteral("bankrupt"), bankrupt},
        {QStringLiteral("stocks"), toArray(stocks)},
        {QStringLiteral("bonds"), toArray(bonds)},
        {QStringLiteral("permits"), toArray(permits)},
    };
}

Player Player::fromJson(const QJsonObject &o)
{
    Player p;
    p.id = o.value(QStringLiteral("id")).toInt(NoPlayer);
    p.name = o.value(QStringLiteral("name")).toString();
    p.marker = o.value(QStringLiteral("marker")).toString();
    p.ai = o.value(QStringLiteral("ai")).toBool();
    p.position = o.value(QStringLiteral("position")).toInt(1);
    p.cash = o.value(QStringLiteral("cash")).toInteger();
    p.deposit = o.value(QStringLiteral("deposit")).toInteger();
    p.skipTurns = o.value(QStringLiteral("skipTurns")).toInt();
    p.laps = o.value(QStringLiteral("laps")).toInt();
    p.bankrupt = o.value(QStringLiteral("bankrupt")).toBool();
    p.stocks = toStringList(o.value(QStringLiteral("stocks")));
    p.bonds = toStringList(o.value(QStringLiteral("bonds")));
    p.permits = toStringList(o.value(QStringLiteral("permits")));
    return p;
}

Player *GameState::findPlayer(PlayerId id)
{
    for (Player &p : players) {
        if (p.id == id)
            return &p;
    }
    return nullptr;
}

const Player *GameState::findPlayer(PlayerId id) const
{
    for (const Player &p : players) {
        if (p.id == id)
            return &p;
    }
    return nullptr;
}

const Player *GameState::currentPlayer() const
{
    if (currentIndex < 0 || currentIndex >= static_cast<int>(players.size()))
        return nullptr;
    return &players[static_cast<std::size_t>(currentIndex)];
}

PlayerId GameState::currentPlayerId() const
{
    const Player *p = currentPlayer();
    return p ? p->id : NoPlayer;
}

int GameState::activePlayerCount() const
{
    int n = 0;
    for (const Player &p : players)
        n += p.bankrupt ? 0 : 1;
    return n;
}

QJsonObject GameState::toJson() const
{
    QJsonArray ps;
    for (const Player &p : players)
        ps.append(p.toJson());
    QJsonObject own;
    for (auto it = owners.cbegin(); it != owners.cend(); ++it)
        own.insert(QString::number(it.key()), it.value());
    QJsonObject bld;
    for (auto it = buildings.cbegin(); it != buildings.cend(); ++it)
        bld.insert(QString::number(it.key()), it.value());
    QJsonArray dice;
    for (int d : lastDice)
        dice.append(d);
    return {
        {QStringLiteral("players"), ps},
        {QStringLiteral("owners"), own},
        {QStringLiteral("buildings"), bld},
        {QStringLiteral("currentIndex"), currentIndex},
        {QStringLiteral("currentPlayer"), currentPlayerId()},
        {QStringLiteral("phase"), toString(phase)},
        {QStringLiteral("lastDice"), dice},
        {QStringLiteral("turn"), turn},
        {QStringLiteral("pendingSquare"), pendingSquare},
        {QStringLiteral("winner"), winner},
    };
}

GameState GameState::fromJson(const QJsonObject &o)
{
    GameState s;
    for (const QJsonValue &v : o.value(QStringLiteral("players")).toArray())
        s.players.push_back(Player::fromJson(v.toObject()));
    const QJsonObject own = o.value(QStringLiteral("owners")).toObject();
    for (auto it = own.begin(); it != own.end(); ++it)
        s.owners.insert(it.key().toInt(), it.value().toInt());
    const QJsonObject bld = o.value(QStringLiteral("buildings")).toObject();
    for (auto it = bld.begin(); it != bld.end(); ++it)
        s.buildings.insert(it.key().toInt(), it.value().toInt());
    s.currentIndex = o.value(QStringLiteral("currentIndex")).toInt();
    s.phase = phaseFromString(o.value(QStringLiteral("phase")).toString());
    for (const QJsonValue &v : o.value(QStringLiteral("lastDice")).toArray())
        s.lastDice.append(v.toInt());
    s.turn = o.value(QStringLiteral("turn")).toInt();
    s.pendingSquare = o.value(QStringLiteral("pendingSquare")).toInt();
    s.winner = o.value(QStringLiteral("winner")).toInt(NoPlayer);
    return s;
}

} // namespace finans
