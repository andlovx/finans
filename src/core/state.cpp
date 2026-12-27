// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/state.h"

#include "core/securities.h"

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
        {QStringLiteral("depositLap"), depositLap},
        {QStringLiteral("skipTurns"), skipTurns},
        {QStringLiteral("laps"), laps},
        {QStringLiteral("bankrupt"), bankrupt},
        {QStringLiteral("stocks"), toArray(stocks)},
        {QStringLiteral("bonds"), toArray(bonds)},
        {QStringLiteral("permits"), toArray(permits)},
        {QStringLiteral("permitsInUse"), toArray(permitsInUse)},
        {QStringLiteral("cards"), toArray(cards)},
        {QStringLiteral("vehicle"), vehicle},
        {QStringLiteral("ticketPrice"), ticketPrice},
        {QStringLiteral("bail"), bail},
        {QStringLiteral("bill"), bill},
        {QStringLiteral("billDue"), billDue},
        {QStringLiteral("prisonPending"), prisonPending},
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
    p.depositLap = o.value(QStringLiteral("depositLap")).toInt(-1);
    p.skipTurns = o.value(QStringLiteral("skipTurns")).toInt();
    p.laps = o.value(QStringLiteral("laps")).toInt();
    p.bankrupt = o.value(QStringLiteral("bankrupt")).toBool();
    p.stocks = toStringList(o.value(QStringLiteral("stocks")));
    p.bonds = toStringList(o.value(QStringLiteral("bonds")));
    p.permits = toStringList(o.value(QStringLiteral("permits")));
    p.permitsInUse = toStringList(o.value(QStringLiteral("permitsInUse")));
    p.cards = toStringList(o.value(QStringLiteral("cards")));
    p.vehicle = o.value(QStringLiteral("vehicle")).toString();
    p.ticketPrice = o.value(QStringLiteral("ticketPrice")).toInteger();
    p.bail = o.value(QStringLiteral("bail")).toInteger();
    p.bill = o.value(QStringLiteral("bill")).toInteger();
    p.billDue = o.value(QStringLiteral("billDue")).toInteger();
    p.prisonPending = o.value(QStringLiteral("prisonPending")).toBool();
    return p;
}

QJsonObject Offer::toJson() const
{
    QJsonObject o{{QStringLiteral("kind"), kind}, {QStringLiteral("price"), price}};
    if (square)
        o.insert(QStringLiteral("square"), square);
    if (!stock.isEmpty())
        o.insert(QStringLiteral("stock"), stock);
    if (!building.isEmpty())
        o.insert(QStringLiteral("building"), building);
    if (!permit.isEmpty())
        o.insert(QStringLiteral("permit"), permit);
    return o;
}

Offer Offer::fromJson(const QJsonObject &o)
{
    Offer f;
    f.kind = o.value(QStringLiteral("kind")).toString();
    f.square = o.value(QStringLiteral("square")).toInt();
    f.stock = o.value(QStringLiteral("stock")).toString();
    f.building = o.value(QStringLiteral("building")).toString();
    f.permit = o.value(QStringLiteral("permit")).toString();
    f.price = o.value(QStringLiteral("price")).toInteger();
    return f;
}

QJsonObject BankPurchase::toJson() const
{
    QJsonObject o{{QStringLiteral("kind"), kind}, {QStringLiteral("price"), price}};
    if (square)
        o.insert(QStringLiteral("square"), square);
    if (!id.isEmpty())
        o.insert(QStringLiteral("id"), id);
    if (!permit.isEmpty())
        o.insert(QStringLiteral("permit"), permit);
    if (startedPermit)
        o.insert(QStringLiteral("startedPermit"), true);
    if (cartelPlot)
        o.insert(QStringLiteral("cartelPlot"), true);
    return o;
}

BankPurchase BankPurchase::fromJson(const QJsonObject &o)
{
    BankPurchase b;
    b.kind = o.value(QStringLiteral("kind")).toString();
    b.square = o.value(QStringLiteral("square")).toInt();
    b.id = o.value(QStringLiteral("id")).toString();
    b.price = o.value(QStringLiteral("price")).toInteger();
    b.permit = o.value(QStringLiteral("permit")).toString();
    b.startedPermit = o.value(QStringLiteral("startedPermit")).toBool();
    b.cartelPlot = o.value(QStringLiteral("cartelPlot")).toBool();
    return b;
}

QJsonObject Choice::toJson() const
{
    QJsonObject o{
        {QStringLiteral("kind"), kind},
        {QStringLiteral("player"), player},
        {QStringLiteral("options"), toArray(options)},
        {QStringLiteral("data"), data},
    };
    if (!plan.isEmpty()) {
        QJsonArray steps;
        for (const Offer &step : plan)
            steps.append(step.toJson());
        o.insert(QStringLiteral("plan"), steps);
    }
    return o;
}

Money Choice::cost(const QString &option) const
{
    const auto amount = [this](const char *key) { return data.value(QLatin1StringView(key)).toInteger(); };
    if (kind == QLatin1StringView("buyTicket") && option == QLatin1StringView("buy"))
        return amount("price");
    if ((kind == QLatin1StringView("drawBond") || kind == QLatin1StringView("buyBond")) && option != QLatin1StringView("skip"))
        return amount("price");
    if (kind == QLatin1StringView("bail") && option == QLatin1StringView("pay"))
        return amount("bail");
    return 0;
}

QString Choice::bestBond(const QList<Money> &prizes) const
{
    const QJsonObject numbers = data.value(QStringLiteral("numbers")).toObject();
    QString best;
    double bestValue = -1;
    for (const QString &o : options) {
        if (!numbers.contains(o))
            continue;
        const double v = expectedBondPrize(numbers.value(o).toInt(), prizes);
        if (v > bestValue) {
            bestValue = v;
            best = o;
        }
    }
    return best;
}

Choice Choice::fromJson(const QJsonObject &o)
{
    Choice c;
    c.kind = o.value(QStringLiteral("kind")).toString();
    c.player = o.value(QStringLiteral("player")).toInt(NoPlayer);
    c.options = toStringList(o.value(QStringLiteral("options")));
    c.data = o.value(QStringLiteral("data")).toObject();
    for (const QJsonValue &v : o.value(QStringLiteral("plan")).toArray())
        c.plan.append(Offer::fromJson(v.toObject()));
    return c;
}

QJsonObject Debt::toJson() const
{
    QJsonArray steps;
    for (const Offer &o : plan)
        steps.append(o.toJson());
    return {
        {QStringLiteral("player"), player},
        {QStringLiteral("reason"), reason},
        {QStringLiteral("to"), to},
        {QStringLiteral("plan"), steps},
    };
}

Debt Debt::fromJson(const QJsonObject &o)
{
    Debt d;
    d.player = o.value(QStringLiteral("player")).toInt(NoPlayer);
    d.reason = o.value(QStringLiteral("reason")).toString();
    d.to = o.value(QStringLiteral("to")).toInt(NoPlayer);
    for (const QJsonValue &v : o.value(QStringLiteral("plan")).toArray())
        d.plan.append(Offer::fromJson(v.toObject()));
    return d;
}

const Debt *GameState::debtOf(PlayerId id) const
{
    for (const Debt &d : debts) {
        if (d.player == id)
            return &d;
    }
    return nullptr;
}

namespace {
QJsonArray intArray(const QList<int> &l)
{
    QJsonArray a;
    for (int v : l)
        a.append(v);
    return a;
}

QList<int> intList(const QJsonValue &v)
{
    QList<int> out;
    for (const QJsonValue &e : v.toArray())
        out.append(e.toInt());
    return out;
}
} // namespace

QJsonObject Cartel::toJson() const
{
    return {
        {QStringLiteral("director"), director},
        {QStringLiteral("members"), intArray(members)},
        {QStringLiteral("target"), target},
        {QStringLiteral("startLaps"), startLaps},
        {QStringLiteral("salary"), salary},
        {QStringLiteral("plots"), intArray(plots)},
        {QStringLiteral("buildings"), intArray(buildings)},
        {QStringLiteral("used"), used},
        {QStringLiteral("dissolvePending"), dissolvePending},
        {QStringLiteral("inviting"), inviting},
        {QStringLiteral("joined"), intArray(joined)},
        {QStringLiteral("offered"), intArray(offered)},
    };
}

Cartel Cartel::fromJson(const QJsonObject &o)
{
    Cartel c;
    c.director = o.value(QStringLiteral("director")).toInt(NoPlayer);
    c.members = intList(o.value(QStringLiteral("members")));
    c.target = o.value(QStringLiteral("target")).toInt(NoPlayer);
    c.startLaps = o.value(QStringLiteral("startLaps")).toInt();
    c.salary = o.value(QStringLiteral("salary")).toInteger();
    c.plots = intList(o.value(QStringLiteral("plots")));
    c.buildings = intList(o.value(QStringLiteral("buildings")));
    c.used = o.value(QStringLiteral("used")).toBool();
    c.dissolvePending = o.value(QStringLiteral("dissolvePending")).toBool();
    c.inviting = o.value(QStringLiteral("inviting")).toInt(NoPlayer);
    c.joined = intList(o.value(QStringLiteral("joined")));
    c.offered = intList(o.value(QStringLiteral("offered")));
    return c;
}

namespace {
QJsonArray toArray(const QList<Offer> &offers)
{
    QJsonArray a;
    for (const Offer &f : offers)
        a.append(f.toJson());
    return a;
}

QList<Offer> toOffers(const QJsonValue &v)
{
    QList<Offer> out;
    for (const QJsonValue &e : v.toArray())
        out.append(Offer::fromJson(e.toObject()));
    return out;
}
} // namespace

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

PlayerId GameState::playerAt(int index) const
{
    const int n = static_cast<int>(players.size());
    if (n == 0)
        return NoPlayer;
    index = ((index % n) + n) % n;
    return order.size() == n ? order.at(index) : static_cast<PlayerId>(index);
}

const Player *GameState::currentPlayer() const
{
    if (currentIndex < 0 || currentIndex >= static_cast<int>(players.size()))
        return nullptr;
    return findPlayer(playerAt(currentIndex));
}

PlayerId GameState::actor() const
{
    switch (phase) {
    case Phase::Lobby:
    case Phase::GameOver:
        return NoPlayer;
    case Phase::AwaitBids:
        return auctionBidders.isEmpty() ? NoPlayer : auctionBidders.constFirst();
    case Phase::AwaitChoice:
        return choices.isEmpty() ? NoPlayer : choices.constFirst().player;
    default:
        return currentPlayerId();
    }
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
    QJsonArray passed;
    for (int n : turnSquares)
        passed.append(n);
    QJsonArray bought;
    for (int n : boughtThisTurn)
        bought.append(n);
    QJsonArray builtNow;
    for (int n : builtThisTurn)
        builtNow.append(n);
    QJsonArray undoList;
    for (const BankPurchase &b : undoable)
        undoList.append(b.toJson());
    QJsonObject mort;
    for (auto it = mortgages.cbegin(); it != mortgages.cend(); ++it)
        mort.insert(QString::number(it.key()), it.value());
    QJsonObject dealMap;
    for (auto it = bankDeals.cbegin(); it != bankDeals.cend(); ++it)
        dealMap.insert(QString::number(it.key()), toArray(it.value()));
    QJsonObject buildPlanMap;
    for (auto it = buildPlans.cbegin(); it != buildPlans.cend(); ++it)
        buildPlanMap.insert(QString::number(it.key()), toArray(it.value()));
    QJsonArray orderList;
    for (PlayerId id : order)
        orderList.append(id);
    QJsonArray bidders;
    for (PlayerId id : auctionBidders)
        bidders.append(id);
    QJsonArray choiceList;
    for (const Choice &c : choices)
        choiceList.append(c.toJson());
    QJsonArray debtList;
    for (const Debt &d : debts)
        debtList.append(d.toJson());
    QJsonObject poolMap;
    for (auto it = pools.cbegin(); it != pools.cend(); ++it)
        poolMap.insert(QString::number(it.key()), it.value());
    return {
        {QStringLiteral("players"), ps},
        {QStringLiteral("owners"), own},
        {QStringLiteral("buildings"), bld},
        {QStringLiteral("order"), orderList},
        {QStringLiteral("currentIndex"), currentIndex},
        {QStringLiteral("currentPlayer"), currentPlayerId()},
        {QStringLiteral("phase"), toString(phase)},
        {QStringLiteral("lastDice"), dice},
        {QStringLiteral("turn"), turn},
        {QStringLiteral("pendingSquare"), pendingSquare},
        {QStringLiteral("winner"), winner},
        {QStringLiteral("turnSquares"), passed},
        {QStringLiteral("boughtThisTurn"), bought},
        {QStringLiteral("builtThisTurn"), builtNow},
        {QStringLiteral("undoable"), undoList},
        {QStringLiteral("purchases"), toArray(purchases)},
        {QStringLiteral("builds"), toArray(builds)},
        {QStringLiteral("loans"), toArray(loans)},
        {QStringLiteral("sales"), toArray(sales)},
        {QStringLiteral("bankDeals"), dealMap},
        {QStringLiteral("buildPlans"), buildPlanMap},
        {QStringLiteral("canDeposit"), canDeposit},
        {QStringLiteral("canWithdraw"), canWithdraw},
        {QStringLiteral("bondPurchase"), bondPurchase},
        {QStringLiteral("mortgages"), mort},
        {QStringLiteral("auctionBonds"), QJsonArray::fromStringList(auctionBonds)},
        {QStringLiteral("auctionBidders"), bidders},
        {QStringLiteral("auctionMinimum"), auctionMinimum},
        {QStringLiteral("auctionCard"), auctionCard},
        {QStringLiteral("auctionSeller"), auctionSeller},
        {QStringLiteral("auctionReturn"), toString(auctionReturn)},
        {QStringLiteral("auctionsLeft"), auctionsLeft},
        {QStringLiteral("choices"), choiceList},
        {QStringLiteral("resumePhase"), toString(resumePhase)},
        {QStringLiteral("debts"), debtList},
        {QStringLiteral("headline"), headline},
        {QStringLiteral("pools"), poolMap},
        {QStringLiteral("groupOwner"), groupOwner},
        {QStringLiteral("cartel"), cartel.toJson()},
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
    for (const QJsonValue &v : o.value(QStringLiteral("order")).toArray())
        s.order.append(v.toInt());
    s.currentIndex = o.value(QStringLiteral("currentIndex")).toInt();
    s.phase = phaseFromString(o.value(QStringLiteral("phase")).toString());
    for (const QJsonValue &v : o.value(QStringLiteral("lastDice")).toArray())
        s.lastDice.append(v.toInt());
    s.turn = o.value(QStringLiteral("turn")).toInt();
    s.pendingSquare = o.value(QStringLiteral("pendingSquare")).toInt();
    s.winner = o.value(QStringLiteral("winner")).toInt(NoPlayer);
    for (const QJsonValue &v : o.value(QStringLiteral("turnSquares")).toArray())
        s.turnSquares.append(v.toInt());
    for (const QJsonValue &v : o.value(QStringLiteral("boughtThisTurn")).toArray())
        s.boughtThisTurn.append(v.toInt());
    for (const QJsonValue &v : o.value(QStringLiteral("builtThisTurn")).toArray())
        s.builtThisTurn.append(v.toInt());
    for (const QJsonValue &v : o.value(QStringLiteral("undoable")).toArray())
        s.undoable.append(BankPurchase::fromJson(v.toObject()));
    s.purchases = toOffers(o.value(QStringLiteral("purchases")));
    s.builds = toOffers(o.value(QStringLiteral("builds")));
    s.loans = toOffers(o.value(QStringLiteral("loans")));
    s.sales = toOffers(o.value(QStringLiteral("sales")));
    const QJsonObject deals = o.value(QStringLiteral("bankDeals")).toObject();
    for (auto it = deals.begin(); it != deals.end(); ++it)
        s.bankDeals.insert(it.key().toInt(), toOffers(it.value()));
    const QJsonObject buildPlans = o.value(QStringLiteral("buildPlans")).toObject();
    for (auto it = buildPlans.begin(); it != buildPlans.end(); ++it)
        s.buildPlans.insert(it.key().toInt(), toOffers(it.value()));
    s.canDeposit = o.value(QStringLiteral("canDeposit")).toBool();
    s.canWithdraw = o.value(QStringLiteral("canWithdraw")).toBool();
    s.bondPurchase = o.value(QStringLiteral("bondPurchase")).toBool();
    const QJsonObject mort = o.value(QStringLiteral("mortgages")).toObject();
    for (auto it = mort.begin(); it != mort.end(); ++it)
        s.mortgages.insert(it.key().toInt(), it.value().toInteger());
    for (const QJsonValue &v : o.value(QStringLiteral("auctionBonds")).toArray())
        s.auctionBonds.append(v.toString());
    for (const QJsonValue &v : o.value(QStringLiteral("auctionBidders")).toArray())
        s.auctionBidders.append(v.toInt());
    s.auctionMinimum = o.value(QStringLiteral("auctionMinimum")).toInteger();
    s.auctionCard = o.value(QStringLiteral("auctionCard")).toString();
    s.auctionSeller = o.value(QStringLiteral("auctionSeller")).toInt(NoPlayer);
    s.auctionReturn = phaseFromString(o.value(QStringLiteral("auctionReturn")).toString(QStringLiteral("awaitEndTurn")));
    s.auctionsLeft = o.value(QStringLiteral("auctionsLeft")).toInt();
    for (const QJsonValue &v : o.value(QStringLiteral("choices")).toArray())
        s.choices.append(Choice::fromJson(v.toObject()));
    s.resumePhase = phaseFromString(o.value(QStringLiteral("resumePhase")).toString(QStringLiteral("awaitEndTurn")));
    for (const QJsonValue &v : o.value(QStringLiteral("debts")).toArray())
        s.debts.append(Debt::fromJson(v.toObject()));
    s.headline = o.value(QStringLiteral("headline")).toString();
    const QJsonObject poolMap = o.value(QStringLiteral("pools")).toObject();
    for (auto it = poolMap.begin(); it != poolMap.end(); ++it)
        s.pools.insert(it.key().toInt(), it.value().toInteger());
    s.groupOwner = o.value(QStringLiteral("groupOwner")).toInt(NoPlayer);
    s.cartel = Cartel::fromJson(o.value(QStringLiteral("cartel")).toObject());
    return s;
}

} // namespace finans
