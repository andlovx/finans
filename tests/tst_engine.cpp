// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/features.h"
#include "ai/levels.h"
#include "ai/network.h"
#include "ai/aidirector.h"
#include "ai/strategies/basicai.h"
#include "ai/strategies/neuralai.h"
#include "core/engine.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>

#include <algorithm>
#include <cmath>
#include <QTest>

using namespace finans;

namespace {
std::unique_ptr<GameEngine> makeEngine(QList<QList<int>> rolls)
{
    Rules rules;
    rules.lapBeforeCards = false;
    rules.drawLots = false; // Anna starts
    auto engine = GameEngine::createDefault(rules, 42);
    auto queue = std::make_shared<QList<QList<int>>>(std::move(rolls));
    engine->setDiceProvider([queue](int) { return queue->isEmpty() ? QList<int>{1, 1} : queue->takeFirst(); });
    engine->addPlayer(QStringLiteral("Anna"), QStringLiteral("car_blue"), false);
    engine->addPlayer(QStringLiteral("Bertil"), QStringLiteral("train_red"), false);
    return engine;
}

Command cmd(CommandType t, PlayerId p)
{
    Command c;
    c.type = t;
    c.player = p;
    return c;
}

Command buy(PlayerId p, int square)
{
    Command c = cmd(CommandType::BuyProperty, p);
    c.args.insert(QStringLiteral("square"), square);
    return c;
}

Command buyStock(PlayerId p, const QString &stock)
{
    Command c = cmd(CommandType::BuyStock, p);
    c.args.insert(QStringLiteral("stock"), stock);
    return c;
}

Command undo(PlayerId p, const QString &key, const QJsonValue &value)
{
    Command c = cmd(CommandType::UndoPurchase, p);
    c.args.insert(key, value);
    return c;
}

bool hasOffer(const QList<Offer> &offers, const QString &kind, int square)
{
    return std::any_of(offers.cbegin(), offers.cend(),
                       [&](const Offer &o) { return o.kind == kind && o.square == square; });
}

Command choose(PlayerId p, const QString &option)
{
    Command c = cmd(CommandType::Choose, p);
    c.args.insert(QStringLiteral("option"), option);
    return c;
}

// Puts the current player on `square`, ready to throw.
void place(GameEngine &e, PlayerId id, int square)
{
    e.stateForTesting().players[static_cast<std::size_t>(id)].position = square;
    e.refreshOffers();
}

// Three players; Anna holds the 100 000 kr share, Bertil and Cecilia form a
// cartel against her after Anna's first throw (3 + 4: Rådhusgatan, 8).
std::unique_ptr<GameEngine> makeCartel(QList<QList<int>> rolls)
{
    rolls.prepend({3, 4});
    auto e = makeEngine(std::move(rolls));
    e->addPlayer(QStringLiteral("Cecilia"), QStringLiteral("boat_green"), false);
    e->start();
    e->stateForTesting().players[0].stocks = {QStringLiteral("koncernen-100000")};
    e->refreshOffers();
    Command roll;
    roll.type = CommandType::RollDice;
    roll.player = 0;
    e->apply(roll);
    for (PlayerId id : {1, 2}) {
        Command c;
        c.type = CommandType::Choose;
        c.player = id;
        c.args.insert(QStringLiteral("option"), QStringLiteral("join"));
        e->apply(c);
    }
    return e;
}

Money offerPrice(const QList<Offer> &offers, const QString &kind, const QString &stock)
{
    for (const Offer &o : offers) {
        if (o.kind == kind && o.stock == stock)
            return o.price;
    }
    return -1;
}

bool hasStock(const QList<Offer> &offers, const QString &id)
{
    return std::any_of(offers.cbegin(), offers.cend(), [&](const Offer &o) { return o.stock == id; });
}

// Where two saves differ, as "path: actual != expected" lines, so that a
// failure shows the fields and not only the start of two long objects.
void jsonDiff(const QJsonValue &a, const QJsonValue &b, const QString &path, QStringList &out)
{
    if (a == b)
        return;
    if (a.isObject() && b.isObject()) {
        const QJsonObject x = a.toObject(), y = b.toObject();
        QStringList keys = x.keys() + y.keys();
        keys.removeDuplicates();
        for (const QString &k : std::as_const(keys))
            jsonDiff(x.value(k), y.value(k), path + u'.' + k, out);
    } else if (a.isArray() && b.isArray() && a.toArray().size() == b.toArray().size()) {
        const QJsonArray x = a.toArray(), y = b.toArray();
        for (qsizetype i = 0; i < x.size(); ++i)
            jsonDiff(x.at(i), y.at(i), path + u'[' + QString::number(i) + u']', out);
    } else {
        // Wrapped in an array so that every kind of value prints as JSON.
        const auto text = [](const QJsonValue &v) {
            return QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact));
        };
        out.append(path + QStringLiteral(": ") + text(a) + QStringLiteral(" != ") + text(b));
    }
}

QString saveDiff(const QJsonObject &actual, const QJsonObject &expected)
{
    QStringList out;
    jsonDiff(actual, expected, QStringLiteral("save"), out);
    return out.join(u'\n');
}
} // namespace

class TestEngine : public QObject
{
    Q_OBJECT

private slots:
    void startGivesStartCash()
    {
        auto e = makeEngine({});
        QVERIFY(e->start().ok);
        QCOMPARE(e->state().players[0].cash, e->rules().startCash);
        QCOMPARE(e->rules().startCash, Rules::loadDefault().startCash);
        QCOMPARE(e->rules().startCash, Money(13750));
        QVERIFY(e->state().phase == Phase::AwaitRoll);
        QCOMPARE(e->state().currentPlayerId(), 0);
    }

    void rejectsOutOfTurn()
    {
        auto e = makeEngine({});
        e->start();
        QVERIFY(!e->apply(cmd(CommandType::RollDice, 1)).ok);
    }

    void reportsCommandsBeforeTheirEvents()
    {
        auto e = makeEngine({{3, 4}});
        e->start();
        QStringList order;
        connect(e.get(), &GameEngine::commandReceived, this, [&](const QJsonObject &c) {
            order.append(QStringLiteral("command:") + c.value(QStringLiteral("command")).toString());
        });
        connect(e.get(), &GameEngine::commandRejected, this, [&](const QJsonObject &, const QString &) {
            order.append(QStringLiteral("rejected"));
        });
        connect(e.get(), &GameEngine::eventOccurred, this, [&](const QJsonObject &ev) {
            order.append(ev.value(QStringLiteral("type")).toString());
        });

        QVERIFY(!e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(order, (QStringList{QStringLiteral("command:") + toString(CommandType::RollDice),
                                     QStringLiteral("rejected")}));

        order.clear();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(order.size() > 1);
        QCOMPARE(order.constFirst(), QStringLiteral("command:") + toString(CommandType::RollDice));
        QVERIFY(!order.contains(QStringLiteral("rejected")));
        QVERIFY(order.contains(QStringLiteral("diceRolled")));
    }

    void landingOnAPlotOffersNothing()
    {
        // Rule a: plots are bought from the bank, not where you land.
        auto e = makeEngine({{3, 4}});
        e->start();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 8);
        QVERIFY(e->state().phase == Phase::AwaitEndTurn);
        QVERIFY(e->state().purchases.isEmpty());
        QVERIFY(!e->apply(buy(0, 8)).ok);
    }

    void buysFromTheBankOnBankSquares()
    {
        auto e = makeEngine({});
        e->start();
        e->stateForTesting().players[0].position = 44;
        e->refreshOffers();
        const auto &offers = e->state().purchases;
        QVERIFY(hasOffer(offers, QStringLiteral("plot"), 8));
        QVERIFY(hasOffer(offers, QStringLiteral("plot"), 13));   // traffic place
        QVERIFY(hasOffer(offers, QStringLiteral("plot"), 23));   // amusement place
        QVERIFY(!hasOffer(offers, QStringLiteral("plot"), 39));  // Sports cabin: by landing only
        QVERIFY(!hasOffer(offers, QStringLiteral("plot"), 6));   // inherited plot
        QVERIFY(hasStock(offers, QStringLiteral("jarnverket-10000")));
        QVERIFY(!hasStock(offers, QStringLiteral("gratisaktie")));

        QVERIFY(e->apply(buy(0, 8)).ok);
        QVERIFY(e->apply(buy(0, 9)).ok);
        QCOMPARE(e->state().ownerOf(8), 0);
        QCOMPARE(e->state().players[0].cash, Money(13750 - 4000));
        QVERIFY(!e->apply(buy(0, 8)).ok); // already owned
        QVERIFY(!e->apply(buy(0, 43)).ok); // 15 000 kr: not enough cash
        Command c = cmd(CommandType::BuyStock, 0);
        c.args.insert(QStringLiteral("stock"), QStringLiteral("jarnverket-10000"));
        QVERIFY(!e->apply(c).ok); // 10 000 kr: not enough cash left
        e->stateForTesting().players[0].cash = 20000;
        QVERIFY(e->apply(c).ok);
        QCOMPARE(e->state().players[0].stocks, QStringList{QStringLiteral("jarnverket-10000")});
        QVERIFY(!hasStock(e->state().purchases, QStringLiteral("jarnverket-10000")));
    }

    void undoesBankPurchasesUntilTheThrow()
    {
        // House rule: the bank takes back this turn's purchases for what they
        // cost, in any order, until the throw; only the buyer may ask.
        auto e = makeEngine({{1, 1}});
        e->start();
        e->stateForTesting().players[0].cash = 20000;
        place(*e, 0, 44);
        QVERIFY(e->apply(buy(0, 8)).ok);
        QVERIFY(e->apply(buy(0, 9)).ok);
        QVERIFY(e->apply(buyStock(0, QStringLiteral("jarnverket-10000"))).ok);
        QCOMPARE(e->state().undoable.size(), 3);
        QCOMPARE(e->state().players[0].cash, Money(20000 - 4000 - 10000));

        QVERIFY(!e->apply(undo(1, QStringLiteral("square"), 8)).ok); // not Bertil's
        QVERIFY(!e->apply(undo(0, QStringLiteral("square"), 10)).ok); // not bought
        QVERIFY(e->apply(undo(0, QStringLiteral("square"), 8)).ok);
        QCOMPARE(e->state().ownerOf(8), NoPlayer);
        QVERIFY(!e->state().boughtThisTurn.contains(8));
        QVERIFY(hasOffer(e->state().purchases, QStringLiteral("plot"), 8));
        QCOMPARE(e->state().players[0].cash, Money(20000 - 2000 - 10000));
        QVERIFY(e->apply(undo(0, QStringLiteral("stock"), QStringLiteral("jarnverket-10000"))).ok);
        QVERIFY(e->state().players[0].stocks.isEmpty());
        QCOMPARE(e->state().players[0].cash, Money(20000 - 2000));
        QVERIFY(!e->apply(undo(0, QStringLiteral("square"), 8)).ok); // only once

        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().undoable.isEmpty());
        QVERIFY(!e->apply(undo(0, QStringLiteral("square"), 9)).ok);
        QCOMPARE(e->state().ownerOf(9), 0);
    }

    void noUndoOnceSomethingWasDoneWithIt()
    {
        // Built on with site permit A: the plot stays bought.
        auto e = makeEngine({});
        e->start();
        e->stateForTesting().players[0].permits = {QStringLiteral("A")};
        place(*e, 0, 44);
        QVERIFY(e->apply(buy(0, 8)).ok);
        Command b = cmd(CommandType::Build, 0);
        b.args.insert(QStringLiteral("square"), 8);
        QVERIFY(e->apply(b).ok);
        QVERIFY(e->state().undoable.isEmpty());
        QVERIFY(!e->apply(undo(0, QStringLiteral("square"), 8)).ok);
        QCOMPARE(e->state().ownerOf(8), 0);
    }

    void undoingThePermitPurchasesFreesThePermit()
    {
        // Rule h: bought away from the bank with site permit A, which stays in
        // use while one such purchase stands, and is unused again after.
        auto e = makeEngine({});
        e->start();
        e->stateForTesting().players[0].permits = {QStringLiteral("A")};
        e->refreshOffers();
        QVERIFY(e->apply(buy(0, 8)).ok);
        QVERIFY(e->apply(buy(0, 9)).ok);
        QCOMPARE(e->state().players[0].permitsInUse, QStringList{QStringLiteral("A")});
        QVERIFY(e->apply(undo(0, QStringLiteral("square"), 8)).ok);
        QCOMPARE(e->state().players[0].permitsInUse, QStringList{QStringLiteral("A")});
        QVERIFY(e->apply(undo(0, QStringLiteral("square"), 9)).ok);
        QVERIFY(e->state().players[0].permitsInUse.isEmpty());
        QCOMPARE(e->state().players[0].permits, QStringList{QStringLiteral("A")});
    }

    void undoesTheBondAndMayBuyAnother()
    {
        // Square 60 sells one bond (rule a): undone, another may be bought.
        auto e = makeEngine({{1, 1}, {4, 4}});
        e->start();
        e->stateForTesting().players[0].position = 55;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 60);
        const Money cash = e->state().players[0].cash;
        Command bb = cmd(CommandType::BuyBond, 0);
        bb.args.insert(QStringLiteral("bond"), QStringLiteral("bond-7"));
        QVERIFY(e->apply(bb).ok);
        QVERIFY(e->apply(undo(0, QStringLiteral("bond"), QStringLiteral("bond-7"))).ok);
        QVERIFY(e->state().players[0].bonds.isEmpty());
        QCOMPARE(e->state().players[0].cash, cash);
        QVERIFY(e->state().bondPurchase);
        bb.args.insert(QStringLiteral("bond"), QStringLiteral("bond-8"));
        QVERIFY(e->apply(bb).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->state().undoable.isEmpty());
    }

    void rentComesFromTheDeed()
    {
        // Anna owns Rådhusgatan (8): 500 kr unbuilt, 5 000 kr with a house.
        // (Anna's second throw, 18 to 24, keeps clear of the amusement places.)
        auto e = makeEngine({{2, 2}, {3, 4}, {3, 3}, {3, 4}});
        e->start();
        e->stateForTesting().owners.insert(8, 0);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(e->state().players[1].cash, Money(13750 - 500));
        QCOMPARE(e->state().players[0].cash, Money(13750 + 500));

        e->stateForTesting().buildings.insert(8, 1);
        e->stateForTesting().players[1].position = 1;
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(e->state().players[1].cash, Money(13750 - 500 - 5000));
    }

    void shareholdersGetADiscount()
    {
        // Rule s, the sheet's own example: 40 000 kr on a built Sågverk, two
        // Sågverket shares give 20 % off.
        auto e = makeEngine({});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(41, 0);
        s.buildings.insert(41, 1);
        s.players[1].stocks = {QStringLiteral("sagverket-20000-1"), QStringLiteral("sagverket-20000-2"),
                               QStringLiteral("jarnverket-10000")};
        int discount = 0;
        QCOMPARE(e->rentFor(s.players[1], 41, &discount), Money(32000));
        QCOMPARE(discount, 20);
        // Unbuilt plots get no discount.
        s.buildings.remove(41);
        QCOMPARE(e->rentFor(s.players[1], 41, &discount), Money(4000));
        QCOMPARE(discount, 0);
    }

    void buildsOnOwnPlotsPassedThisTurn()
    {
        // 1 -> 9 passes Rådhusgatan (8) and stops on Kyrkogatan (9).
        auto e = makeEngine({{4, 4}});
        e->start();
        e->stateForTesting().owners.insert(8, 0);
        e->stateForTesting().owners.insert(9, 0);
        e->stateForTesting().owners.insert(14, 0);
        QVERIFY(e->state().builds.isEmpty());
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().builds.size(), 2);
        QVERIFY(hasOffer(e->state().builds, QStringLiteral("build"), 8));
        QVERIFY(!hasOffer(e->state().builds, QStringLiteral("build"), 14)); // not passed
        Command c = cmd(CommandType::Build, 0);
        c.args.insert(QStringLiteral("square"), 8);
        QVERIFY(e->apply(c).ok);
        QCOMPARE(e->state().buildings.value(8), 1);
        QCOMPARE(e->state().players[0].cash, Money(13750 - 2000));
        QVERIFY(!e->apply(c).ok); // one building per plot
        QCOMPARE(e->buildingsLeft(QStringLiteral("house")), 7);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->state().builds.isEmpty());
    }

    void sportsCabinIsBoughtByLanding()
    {
        auto e = makeEngine({{3, 3}});
        e->start();
        e->stateForTesting().players[0].position = 33;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 39);
        QVERIFY(e->state().phase == Phase::AwaitBuyDecision);
        QVERIFY(e->apply(cmd(CommandType::BuyProperty, 0)).ok);
        QCOMPARE(e->state().ownerOf(39), 0);
        QCOMPARE(e->state().players[0].cash, Money(13750 - 500));
    }

    void owningAllSharesWins()
    {
        auto e = makeEngine({});
        e->start();
        GameState &s = e->stateForTesting();
        for (const StockType &st : e->securities().stocks) {
            if (!st.free && st.id != QLatin1StringView("hantverkshusen-10000"))
                s.players[0].stocks.append(st.id);
        }
        s.players[0].position = 50;
        e->refreshOffers();
        Command c = cmd(CommandType::BuyStock, 0);
        c.args.insert(QStringLiteral("stock"), QStringLiteral("hantverkshusen-10000"));
        QVERIFY(e->apply(c).ok);
        QVERIFY(e->state().phase == Phase::GameOver);
        QCOMPARE(e->state().winner, 0);
    }

    void debtsAreCoveredBySellingToTheBank()
    {
        // Bertil owes 5 000 kr rent with 300 kr in cash and a share the bank
        // buys back for 10 000 kr.
        auto e = makeEngine({{2, 2}, {3, 4}});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        s.buildings.insert(8, 1);
        s.players[1].cash = 300;
        s.players[1].stocks = {QStringLiteral("sagverket-10000")};
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QVERIFY(!e->state().players[1].bankrupt);
        QVERIFY(e->state().players[1].stocks.isEmpty());
        QCOMPARE(e->state().players[1].cash, Money(300 + 10000 - 5000));
        QCOMPARE(e->state().players[0].cash, Money(13750 + 5000));
    }

    void bankruptcyGivesTheCreditorTheCash()
    {
        // Rule u: Bertil cannot pay 5 000 kr. His house plot is mortgaged for
        // 4 000 kr (rule c), and Anna gets all he has: 4 300 kr.
        auto e = makeEngine({{2, 2}, {3, 4}});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        s.buildings.insert(8, 1);
        s.owners.insert(14, 1); // Strandvägen: lent on, but not bought back
        s.players[1].cash = 300;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QVERIFY(e->state().players[1].bankrupt);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 4300));
        QCOMPARE(e->state().ownerOf(14), NoPlayer);
        QVERIFY(e->state().phase == Phase::GameOver);
        QCOMPARE(e->state().winner, 0);
    }

    // Bertil, who settles his own debts, has 2 000 kr and lands on Anna's
    // built Rådhusgatan: 5 000 kr. Strandvägen (14) is lent on for 4 000 kr.
    std::unique_ptr<GameEngine> bertilInDebt()
    {
        auto e = makeEngine({{2, 2}, {3, 4}});
        e->start();
        e->setSettlesOwnDebts(1, true);
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        s.buildings.insert(8, 1);
        s.owners.insert(14, 1);
        s.players[1].cash = 2000;
        e->apply(cmd(CommandType::RollDice, 0));
        e->apply(cmd(CommandType::EndTurn, 0));
        e->apply(cmd(CommandType::RollDice, 1));
        return e;
    }

    void aPlayerInDebtIsOfferedLoansAndSales()
    {
        auto e = bertilInDebt();
        const GameState &s = e->state();
        // Anna has her rent; Bertil owes 3 000 kr, and the game waits.
        QCOMPARE(s.players[0].cash, Money(13750 + 5000));
        QCOMPARE(s.players[1].cash, Money(-3000));
        QVERIFY(!s.players[1].bankrupt);
        QCOMPARE(s.debts.size(), 1);
        const Debt &d = s.debts.first();
        QCOMPARE(d.player, 1);
        QCOMPARE(d.to, 0);
        QCOMPARE(d.reason, QStringLiteral("rent"));
        QCOMPARE(d.plan.size(), 1);
        QCOMPARE(d.plan.first().kind, QStringLiteral("mortgage"));
        QCOMPARE(d.plan.first().square, 14);
        QCOMPARE(d.plan.first().price, Money(4000));
        QVERIFY(!e->apply(cmd(CommandType::EndTurn, 1)).ok);
        QVERIFY(!e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->legalCommands(0).isEmpty());
        QVERIFY(e->legalCommands(1).first().type == CommandType::SettleDebt);
        // He takes the suggestion.
        QVERIFY(!e->apply(cmd(CommandType::SettleDebt, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::SettleDebt, 1)).ok);
        QCOMPARE(s.players[1].cash, Money(1000));
        QCOMPARE(s.mortgages.value(14), Money(4000));
        QVERIFY(s.debts.isEmpty());
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
    }

    void aPlayerInDebtMaySettleItThemselves()
    {
        // Bertil takes the loan on Strandvägen himself: the debt is settled
        // as soon as his cash is back.
        auto e = bertilInDebt();
        const GameState &s = e->state();
        Command loan = cmd(CommandType::Mortgage, 1);
        loan.args.insert(QStringLiteral("square"), 14);
        QVERIFY(e->apply(loan).ok);
        QVERIFY(s.debts.isEmpty());
        QCOMPARE(s.players[1].cash, Money(1000));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
    }

    void aDebtTheComputerTakesOverIsSettled()
    {
        // Bertil leaves the table: the computer takes the suggestion.
        auto e = bertilInDebt();
        e->setSettlesOwnDebts(1, false);
        QVERIFY(e->state().debts.isEmpty());
        QCOMPARE(e->state().players[1].cash, Money(1000));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
    }

    void aDebtLoansAndSalesCannotCoverIsBankruptcy()
    {
        // As in bankruptcyGivesTheCreditorTheCash: no waiting with 300 kr.
        auto e = makeEngine({{2, 2}, {3, 4}});
        e->start();
        e->setSettlesOwnDebts(1, true);
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        s.buildings.insert(8, 1);
        s.owners.insert(14, 1);
        s.players[1].cash = 300;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QVERIFY(e->state().players[1].bankrupt);
        QVERIFY(e->state().debts.isEmpty());
        QCOMPARE(e->state().players[0].cash, Money(13750 + 4300));
    }

    void moveToSquareChains()
    {
        // 1 -> 5 "Fortsätt till ruta 18" -> Måleri.
        auto e = makeEngine({{2, 2}});
        e->start();
        QSignalSpy moved(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 18);
    }

    void borstipsOnSquareOneOnlyWhenComingRound()
    {
        // Rule x: past 60 a player stops on 1 and takes a Börstips; sent back
        // to 1 from square 11 ("Gå tillbaka till ruta 1") they take none.
        auto drawn = [](const QSignalSpy &spy) {
            for (const QList<QVariant> &args : spy) {
                if (args.first().toJsonObject().value(QStringLiteral("type")).toString() == QLatin1StringView("cardDrawn"))
                    return true;
            }
            return false;
        };
        auto e = makeEngine({{4, 6}});
        e->start();
        QSignalSpy back(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // 1 -> 11 -> back to 1
        QCOMPARE(e->state().players[0].position, 1);
        QVERIFY(!drawn(back));

        auto round = makeEngine({{2, 3}});
        round->start();
        place(*round, 0, 58);
        QSignalSpy past(round.get(), &GameEngine::eventOccurred);
        QVERIFY(round->apply(cmd(CommandType::RollDice, 0)).ok); // past 60, stops on 1
        QCOMPARE(round->state().players[0].position, 1);
        QVERIFY(drawn(past));
    }

    void bankBranchSendsOnThroughTheBank()
    {
        // Square 30 "Har Ni 10.000:- insatt i banken fortsätt till ruta 1":
        // on, like the other "Fortsätt" squares, through the bank (gratuity,
        // the vehicle back, rule f) to square 1 and its Börstips (rule x).
        auto has = [](const QSignalSpy &spy, const char *type) {
            for (const QList<QVariant> &args : spy) {
                if (args.first().toJsonObject().value(QStringLiteral("type")).toString() == QLatin1StringView(type))
                    return true;
            }
            return false;
        };
        auto e = makeEngine({{1, 3}, {2, 2}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].deposit = 10000;
        s.players[0].vehicle = QStringLiteral("taxi");
        s.players[0].ticketPrice = 100;
        const int laps = s.players[0].laps;
        place(*e, 0, 24); // 4 + 2 for the taxi: square 30
        QSignalSpy spy(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 1);
        QVERIFY(e->state().players[0].vehicle.isEmpty());
        QCOMPARE(e->state().players[0].laps, laps + 1);
        QVERIFY(has(spy, "gratuity"));
        QVERIFY(has(spy, "cardDrawn"));
    }

    void cashCallOnTheThirtyAndFortyPercentShares()
    {
        // Square 44: holders of 30 % and 40 % shares pay 10 % of their face
        // value (aktiekapital); other shares do not count. 40 -> 44, and the
        // gratuity throw 1 + 1 pays 2 000 kr.
        auto e = makeEngine({{2, 2}, {1, 1}});
        e->start();
        e->stateForTesting().players[0].position = 40;
        e->stateForTesting().players[0].stocks = {QStringLiteral("jarnverket-20000-1"),     // 40 %
                                                  QStringLiteral("pappersbruket-10000"),    // 30 %
                                                  QStringLiteral("affarscentrum-50000-1")}; // 50 %
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 44);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 2000 - 3000));
    }

    void prisonSkipsTurns()
    {
        // 1 -> 2 (prison) with a single die of 1.
        auto e = makeEngine({{1, 0}});
        e->start();
        e->apply(cmd(CommandType::RollDice, 0));
        QCOMPARE(e->state().players[0].skipTurns, 2);
        e->apply(cmd(CommandType::EndTurn, 0));
        QCOMPARE(e->state().currentPlayerId(), 1);
    }

    void gratuityWhenMovingIntoTheBank()
    {
        // Rule o: 40 -> 46 passes into the bank; the extra throw 3 + 2 pays 5 000 kr.
        auto e = makeEngine({{3, 3}, {3, 2}});
        e->start();
        e->stateForTesting().players[0].position = 40;
        e->stateForTesting().players[1].cash = 0; // no bids in the auction on 46
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 46);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 5000));
    }

    void depositsNeedALapAndPayInterestOnFullWithdrawal()
    {
        auto e = makeEngine({});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].position = 50;
        e->refreshOffers();
        QVERIFY(!e->state().canDeposit); // not before the first lap (rule m)
        s.players[0].laps = 1;
        e->refreshOffers();
        QVERIFY(e->state().canDeposit);
        Command dep = cmd(CommandType::Deposit, 0);
        dep.args.insert(QStringLiteral("amount"), 10000);
        QVERIFY(e->apply(dep).ok);
        QCOMPARE(e->state().players[0].deposit, Money(10000));
        QCOMPARE(e->state().players[0].cash, Money(3750));
        QVERIFY(!e->state().canWithdraw); // a lap must pass (rule b)
        QVERIFY(!e->apply(dep).ok);
        s.players[0].laps = 2;
        e->refreshOffers();
        Command wd = cmd(CommandType::Withdraw, 0);
        wd.args.insert(QStringLiteral("amount"), 4000);
        QVERIFY(e->apply(wd).ok); // part: no interest
        QCOMPARE(e->state().players[0].cash, Money(7750));
        wd.args.insert(QStringLiteral("amount"), 6000);
        QVERIFY(e->apply(wd).ok); // the rest: 10 % interest on it
        QCOMPARE(e->state().players[0].cash, Money(7750 + 6000 + 600));
        QCOMPARE(e->state().players[0].deposit, Money(0));
    }

    void mortgagedPlotsPayNoRentAndAreRedeemedBeforeThrowing()
    {
        auto e = makeEngine({{2, 2}, {3, 4}, {2, 2}});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        s.buildings.insert(8, 1);
        e->refreshOffers();
        QCOMPARE(e->mortgageValue(8), Money(4000));
        // Mortgaged earlier, to pay something (house rule: loans only to pay).
        s.mortgages.insert(8, 4000);
        s.players[0].cash += 4000;
        e->refreshOffers();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        Command red = cmd(CommandType::Redeem, 0);
        red.args.insert(QStringLiteral("square"), 8);
        QVERIFY(!e->apply(red).ok); // only before throwing (rule b)
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(e->state().players[1].position, 8);
        QCOMPARE(e->state().players[1].cash, Money(13750)); // no rent (rule c)
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        QVERIFY(e->apply(red).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750));
        QVERIFY(e->state().mortgages.isEmpty());
        // A shop plot: the plot is lent on, the shop is not (rule n).
        s.owners.insert(17, 0);
        s.buildings.insert(17, 1);
        QCOMPARE(e->mortgageValue(17), Money(3000));
    }

    void theBankBuysBackAtDeedPrices()
    {
        auto e = makeEngine({});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(41, 0);
        s.buildings.insert(41, 1);
        s.owners.insert(14, 0); // "Återköpes ej"
        s.players[0].stocks = {QStringLiteral("jarnverket-20000-1")};
        e->refreshOffers();
        QCOMPARE(e->state().sales.size(), 2);
        Command sell = cmd(CommandType::SellToBank, 0);
        sell.args.insert(QStringLiteral("square"), 41);
        QVERIFY(e->apply(sell).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 30000));
        QCOMPARE(e->state().ownerOf(41), NoPlayer);
        QVERIFY(!e->state().buildings.contains(41));
        sell.args = {{QStringLiteral("stock"), QStringLiteral("jarnverket-20000-1")}};
        QVERIFY(e->apply(sell).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 30000 + 10000));
        sell.args = {{QStringLiteral("square"), 14}};
        QVERIFY(!e->apply(sell).ok);
    }

    void squareSixtyPaysInterestAndDividendsAndSellsABond()
    {
        // 57 -> 60 by "Continue to square 60"; no gratuity (already in the bank).
        auto e = makeEngine({{1, 1}, {4, 4}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].position = 55;
        s.players[0].deposit = 5000;
        s.players[0].stocks = {QStringLiteral("jarnverket-10000"), QStringLiteral("gratisaktie")};
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 60);
        // 500 kr interest, 4 000 + 5 000 kr dividends; the free share goes back.
        QCOMPARE(e->state().players[0].cash, Money(13750 + 500 + 9000));
        QCOMPARE(e->state().players[0].stocks, QStringList{QStringLiteral("jarnverket-10000")});
        QVERIFY(e->state().bondPurchase);
        Command bb = cmd(CommandType::BuyBond, 0);
        bb.args.insert(QStringLiteral("bond"), QStringLiteral("bond-7"));
        QVERIFY(e->apply(bb).ok);
        QCOMPARE(e->state().players[0].bonds, QStringList{QStringLiteral("bond-7")});
        bb.args.insert(QStringLiteral("bond"), QStringLiteral("bond-8"));
        QVERIFY(!e->apply(bb).ok); // one bond only
    }

    void smallDrawPaysByDiceNumbers()
    {
        // 55 -> 59 lands on the small draw; the banker throws 4 + 3:
        // no. 7 wins 10 000, no. 4 wins 5 000, no. 3 wins 3 000.
        auto e = makeEngine({{2, 2}, {4, 3}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].position = 55;
        s.players[0].bonds = {QStringLiteral("bond-7"), QStringLiteral("bond-5")};
        s.players[1].bonds = {QStringLiteral("bond-3")};
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 59);
        // Rule t: first the player may buy a bond; the draw waits.
        QVERIFY(e->state().phase == Phase::AwaitChoice);
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("drawBond"));
        QCOMPARE(e->state().players[0].cash, Money(13750));
        QVERIFY(e->apply(choose(0, QStringLiteral("skip"))).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 10000));
        QCOMPARE(e->state().players[0].bonds, QStringList{QStringLiteral("bond-5")});
        QCOMPARE(e->state().players[1].cash, Money(13750 + 3000));
        QVERIFY(e->state().players[1].bonds.isEmpty());
        QVERIFY(!e->state().bondPurchase); // the bond was offered before the draw
    }

    void aBondBoughtBeforeTheDrawCanWin()
    {
        // 55 -> 59; Anna buys no. 7, then the banker throws 4 + 3.
        auto e = makeEngine({{2, 2}, {4, 3}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].position = 55;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        const QStringList options = e->state().choices.first().options;
        QVERIFY(options.contains(QStringLiteral("bond-7")));
        QVERIFY(!options.contains(QStringLiteral("bond-1"))); // the free bond is not sold
        QVERIFY(e->apply(choose(0, QStringLiteral("bond-7"))).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750 - 50 + 10000));
        QVERIFY(e->state().players[0].bonds.isEmpty()); // a winning bond goes back to the bank
        QVERIFY(e->state().phase == Phase::AwaitEndTurn);
    }

    void equalDiceGiveTheLowestPrizeToTheNumberBelow()
    {
        // Two 1s: 2 wins the top prize, 1 the second and 12 the lowest.
        auto e = makeEngine({{2, 2}, {1, 1}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].position = 55;
        s.players[1].bonds = {QStringLiteral("bond-12")};
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(choose(0, QStringLiteral("skip"))).ok);
        QCOMPARE(e->state().players[1].cash, Money(13750 + 3000));
    }

    void computerPlayersWaitWhileAScreenIsBusy()
    {
        // The board still shows what happened: the computer does not throw
        // until it is done.
        auto e = makeEngine({{1, 2}});
        e->start();
        ai::AiDirector director(e.get());
        director.setThinkDelay(0);
        director.setStepDelay(0);
        director.setWaiting(true);
        director.control(0, std::make_shared<ai::BasicAi>());
        QTest::qWait(50);
        QVERIFY(e->state().phase == Phase::AwaitRoll);
        QCOMPARE(e->state().players[0].position, 1);
        director.setWaiting(false);
        QTRY_VERIFY(e->state().players[0].position != 1);
    }

    void computerBidsByTheBondsWorth()
    {
        // 40 -> 46: the bank auctions bonds 2-12, and the computer bids by
        // the best one's worth in the draws and by its level, not a fixed sum.
        auto e = makeEngine({{3, 3}, {1, 1}});
        e->start();
        e->stateForTesting().players[0].position = 40;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().phase == Phase::AwaitBids);
        const double worth = 2 * expectedBondPrize(6, Rules().smallDrawPrizes);
        const Money normal = ai::BasicAi().bid(e->state(), 1);
        const Money expert = ai::BasicAi(3000, 0.7).bid(e->state(), 1);
        QVERIFY(normal >= worth * 0.5 * 0.8 - 100 && normal <= worth * 0.5 * 1.2);
        QVERIFY(expert > normal);
        QCOMPARE(normal % 100, Money(0));
        // Only bond 2 left: worth less, so a lower bid.
        e->stateForTesting().auctionBonds = {QStringLiteral("bond-2")};
        QVERIFY(ai::BasicAi().bid(e->state(), 1) < normal);
        // Never below the reserve: with 3 500 kr cash it bids at most 500 kr.
        e->stateForTesting().auctionBonds = {QStringLiteral("bond-6")};
        e->stateForTesting().players[1].cash = 3500;
        QCOMPARE(ai::BasicAi().bid(e->state(), 1), Money(500));
        e->stateForTesting().players[1].cash = 3000;
        QCOMPARE(ai::BasicAi().bid(e->state(), 1), Money(0));
    }

    void bondAuctionGoesToTheHighestSealedBid()
    {
        // 40 -> 46: gratuity throw 1 + 1, then everyone bids.
        auto e = makeEngine({{3, 3}, {1, 1}});
        e->start();
        e->stateForTesting().players[0].position = 40;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().phase == Phase::AwaitBids);
        // Bond 1 is the free bond: the bank auctions one of 2–12.
        QCOMPARE(e->state().auctionBonds.size(), 11);
        QCOMPARE(e->state().auctionBonds.first(), QStringLiteral("bond-2"));
        QCOMPARE(e->state().auctionBidders, (QList<PlayerId>{0, 1}));
        QVERIFY(!e->apply(cmd(CommandType::EndTurn, 0)).ok);
        Command bid = cmd(CommandType::PlaceBid, 1);
        bid.args.insert(QStringLiteral("amount"), 20);
        QVERIFY(!e->apply(bid).ok); // below the bond's 50 kr
        bid.args.insert(QStringLiteral("amount"), 1500);
        QVERIFY(e->apply(bid).ok);
        QVERIFY(!e->apply(bid).ok); // one bid each
        Command mine = cmd(CommandType::PlaceBid, 0);
        mine.args.insert(QStringLiteral("amount"), 1000);
        QVERIFY(e->apply(mine).ok);
        // The winner has paid and picks the bond by its number.
        QVERIFY(e->state().phase == Phase::AwaitChoice);
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("pickBond"));
        QCOMPARE(e->state().choices.first().player, PlayerId(1));
        QCOMPARE(e->state().choices.first().options.size(), 11);
        QCOMPARE(e->state().players[1].cash, Money(13750 - 1500));
        QVERIFY(!e->apply(choose(1, QStringLiteral("bond-1"))).ok); // the free bond is not for sale
        QVERIFY(e->apply(choose(1, QStringLiteral("bond-7"))).ok);
        QVERIFY(e->state().phase == Phase::AwaitEndTurn);
        QCOMPARE(e->state().players[1].bonds, QStringList{QStringLiteral("bond-7")});
        QCOMPARE(e->state().players[1].cash, Money(13750 - 1500));
        QCOMPARE(e->state().players[0].cash, Money(13750 + 2000));
    }

    // --- Step 4: special places --------------------------------------------

    void taxiTicketAddsStepsUntilTheBank()
    {
        // Rule f: Taxi (7) belongs to the bank; the ticket costs 100 kr and adds 2.
        auto e = makeEngine({{3, 3}, {2, 3}, {1, 2}});
        e->start();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().phase == Phase::AwaitChoice);
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("buyTicket"));
        QVERIFY(!e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(choose(0, QStringLiteral("buy"))).ok);
        QCOMPARE(e->state().players[0].vehicle, QStringLiteral("taxi"));
        QCOMPARE(e->state().players[0].cash, Money(13750 - 100));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok); // to the inherited plot
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        // 3 + 2 steps: 7 to 12, which sends the car on to 51 through the bank.
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 51);
        QVERIFY(e->state().players[0].vehicle.isEmpty());
    }

    void ownerDecidesOnTicketSales()
    {
        // Bertil owns the Central station (10): the ticket is 2 000 kr, to him.
        auto e = makeEngine({{4, 5}});
        e->start();
        e->stateForTesting().owners.insert(10, 1);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("sellTicket"));
        QCOMPARE(e->state().choices.first().player, 1);
        QVERIFY(!e->apply(choose(0, QStringLiteral("sell"))).ok);
        QSignalSpy events(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(choose(1, QStringLiteral("sell"))).ok);
        // Anna had no say: the payment tells the screens so.
        const QJsonObject paid = firstEvent(events, QStringLiteral("cashTransferred"));
        QCOMPARE(paid.value(QStringLiteral("reason")).toString(), QStringLiteral("ticket"));
        QVERIFY(paid.value(QStringLiteral("forced")).toBool());
        QCOMPARE(e->state().players[0].vehicle, QStringLiteral("centralstation"));
        QCOMPARE(e->state().players[0].cash, Money(13750 - 2000));
        QCOMPARE(e->state().players[1].cash, Money(13750 + 2000));
        QVERIFY(e->state().phase == Phase::AwaitEndTurn);
    }

    void boatPassengerChoosesOneStepMoreOrLess()
    {
        auto e = makeEngine({{3, 3}, {2, 3}, {1, 2}});
        e->start();
        place(*e, 0, 25);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // the Harbour, 31
        QVERIFY(e->apply(choose(0, QStringLiteral("buy"))).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750 - 500));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("harbourStep"));
        QVERIFY(e->apply(choose(0, QStringLiteral("minus"))).ok);
        QCOMPARE(e->state().players[0].position, 33);
    }

    void airportTicketFliesToTheBank()
    {
        auto e = makeEngine({{6, 6}, {1, 1}});
        e->start();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(choose(0, QStringLiteral("buy"))).ok);
        QCOMPARE(e->state().players[0].position, 44);
        QVERIFY(e->state().players[0].vehicle.isEmpty());
        QCOMPARE(e->state().players[0].cash, Money(13750 - 3000 + 2000)); // gratuity 1 + 1
    }

    void flyingOverOwnPlotsGivesNoBuilding()
    {
        // Rule f: the flight "hoppar direkt till ruta 44", so Strandvägen
        // (14), flown over, is not passed and cannot be built on (rule a).
        auto e = makeEngine({{6, 6}, {1, 1}});
        e->start();
        e->stateForTesting().owners.insert(14, 0);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(choose(0, QStringLiteral("buy"))).ok);
        QCOMPARE(e->state().players[0].position, 44);
        QVERIFY(!hasOffer(e->state().builds, QStringLiteral("build"), 14));
    }

    // Anna has 2 000 kr and Strandvägen (14), lent on for 4 000 kr, and
    // stops on the Airport (13): the ticket is 3 000 kr.
    std::unique_ptr<GameEngine> annaShortOfATicket()
    {
        auto e = makeEngine({{6, 6}, {1, 1}});
        e->start();
        e->stateForTesting().players[0].cash = 2000;
        e->stateForTesting().owners.insert(14, 0);
        e->apply(cmd(CommandType::RollDice, 0));
        return e;
    }

    void aPlotJustBoughtCannotPayForTheNext()
    {
        // House rule: on the bank square, a plot bought cannot be mortgaged
        // for its price to buy the next in the same turn. Plots owned
        // before can; from the next turn on, the new one can too.
        auto e = makeEngine({{1, 2}});
        e->start();
        GameState &s = e->stateForTesting();
        place(*e, 0, 50);
        s.players[0].cash = 5000;
        s.owners.insert(14, 0);
        s.owners.insert(15, 0);
        e->refreshOffers();
        QVERIFY(e->apply(buy(0, 27)).ok);
        QCOMPARE(e->state().players[0].cash, Money(0));
        QVERIFY(!hasOffer(e->state().loans, QStringLiteral("mortgage"), 27));
        Command m = cmd(CommandType::Mortgage, 0);
        m.args.insert(QStringLiteral("square"), 27);
        QVERIFY(!e->apply(m).ok);
        QVERIFY(!e->apply(buy(0, 28)).ok);
        for (int square : {14, 15}) {
            Command owned = cmd(CommandType::Mortgage, 0);
            owned.args.insert(QStringLiteral("square"), square);
            QVERIFY(e->apply(owned).ok);
        }
        QCOMPARE(e->state().players[0].cash, Money(8000));
        QVERIFY(e->apply(buy(0, 28)).ok);
        QVERIFY(!hasOffer(e->state().loans, QStringLiteral("mortgage"), 28));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QCOMPARE(e->state().currentPlayerId(), 1);
        QVERIFY(hasOffer(e->state().bankDeals.value(0), QStringLiteral("mortgage"), 27));
        QVERIFY(e->apply(m).ok);
        QCOMPARE(e->state().mortgages.value(27), Money(5000));
    }

    void loansForAChoiceGoOnWhenTheCashCoversIt()
    {
        // 2 000 kr for a 3 000 kr ticket: one loan covers it, and more
        // can be taken (rule b: at any time).
        auto e = annaShortOfATicket();
        GameState &s = e->stateForTesting();
        s.owners.insert(15, 0);
        e->refreshOffers();
        QVERIFY(hasOffer(e->state().loans, QStringLiteral("mortgage"), 15));
        Command m = cmd(CommandType::Mortgage, 0);
        m.args.insert(QStringLiteral("square"), 14);
        QVERIFY(e->apply(m).ok);
        QCOMPARE(e->state().players[0].cash, Money(6000));
        QVERIFY(hasOffer(e->state().loans, QStringLiteral("mortgage"), 15));
        QVERIFY(e->apply(choose(0, QStringLiteral("refuse"))).ok);
        m.args.insert(QStringLiteral("square"), 15);
        QVERIFY(e->apply(m).ok);
        QCOMPARE(e->state().players[0].cash, Money(10000));
    }

    void aTicketMayBeBoughtWithTheSuggestedLoan()
    {
        // Rule b: loans at any time. The choice says what would cover it.
        auto e = annaShortOfATicket();
        const GameState &s = e->state();
        QCOMPARE(s.choices.first().kind, QStringLiteral("buyTicket"));
        QCOMPARE(s.choices.first().cost(QStringLiteral("buy")), Money(3000));
        QCOMPARE(s.choices.first().plan.size(), 1);
        QCOMPARE(s.choices.first().plan.first().square, 14);
        // Buying is offered only with the loan; from cash alone it fails.
        bool offered = false;
        for (const Command &c : e->legalCommands(0)) {
            if (c.args.value(QStringLiteral("option")).toString() == QStringLiteral("buy")) {
                QVERIFY(c.args.value(QStringLiteral("raise")).toBool());
                offered = true;
            }
        }
        QVERIFY(offered);
        QVERIFY(!e->apply(choose(0, QStringLiteral("buy"))).ok);
        Command raise = choose(0, QStringLiteral("buy"));
        raise.args.insert(QStringLiteral("raise"), true);
        QVERIFY(e->apply(raise).ok);
        QCOMPARE(s.mortgages.value(14), Money(4000));
        QCOMPARE(s.players[0].position, 44);
        QCOMPARE(s.players[0].cash, Money(2000 + 4000 - 3000 + 2000)); // gratuity 1 + 1
    }

    void theComputerBorrowsForATicket()
    {
        // The rule-based player takes the loan on Strandvägen and flies.
        auto e = annaShortOfATicket();
        ai::BasicAi bot;
        const auto c = bot.decide(e->state(), e->board(), 0);
        QVERIFY(c && c->type == CommandType::Choose);
        QCOMPARE(c->args.value(QStringLiteral("option")).toString(), QStringLiteral("buy"));
        QVERIFY(e->apply(*c).ok);
        QCOMPARE(e->state().mortgages.value(14), Money(4000));
        QCOMPARE(e->state().players[0].position, 44);
    }

    void theComputerSellsNothingForATicket()
    {
        // With nothing to borrow on, only to sell (a share), it says no.
        auto e = makeEngine({{6, 6}});
        e->start();
        e->stateForTesting().players[0].cash = 2000;
        e->stateForTesting().players[0].stocks.append(QStringLiteral("affarscentrum-50000-1"));
        e->apply(cmd(CommandType::RollDice, 0));
        QCOMPARE(e->state().choices.first().plan.first().kind, QStringLiteral("sellStock"));
        ai::BasicAi bot;
        const auto c = bot.decide(e->state(), e->board(), 0);
        QVERIFY(c);
        QCOMPARE(c->args.value(QStringLiteral("option")).toString(), QStringLiteral("refuse"));
    }

    void theComputerBorrowsForBail()
    {
        // "Anhållen": 6 000 kr bail. Anna has 2 000 kr and a house plot to
        // borrow 4 000 kr on: she is asked, and pays with the loan.
        auto e = makeEngine({{3, 3}, {2, 3}});
        e->start();
        e->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("anhallen"));
        place(*e, 0, 10);
        GameState &s = e->stateForTesting();
        s.players[0].cash = 2000;
        s.owners.insert(14, 0);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // Börstips on 16
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("bail"));
        ai::BasicAi bot;
        const auto c = bot.decide(e->state(), e->board(), 0);
        QVERIFY(c);
        QCOMPARE(c->args.value(QStringLiteral("option")).toString(), QStringLiteral("pay"));
        QVERIFY(e->apply(*c).ok);
        QCOMPARE(e->state().mortgages.value(14), Money(4000));
        QCOMPARE(e->state().players[0].position, 16);
        QCOMPARE(e->state().players[0].cash, Money(0));
    }

    void theComputerBorrowsForADrawBond()
    {
        // 55 -> 59 with 20 kr: no. 6, worth the most on average, is
        // offered against a loan, and wins.
        auto e = makeEngine({{2, 2}, {4, 2}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].position = 55;
        s.players[0].cash = 20;
        s.owners.insert(14, 0);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().choices.first().options.contains(QStringLiteral("bond-6")));
        ai::BasicAi bot;
        const auto c = bot.decide(e->state(), e->board(), 0);
        QVERIFY(c);
        QCOMPARE(c->args.value(QStringLiteral("option")).toString(), QStringLiteral("bond-6"));
        QVERIFY(e->apply(*c).ok);
        QCOMPARE(e->state().mortgages.value(14), Money(4000));
        QCOMPARE(e->state().players[0].cash, Money(20 + 4000 - 50 + 10000));
    }

    void aTicketMayBeBoughtAfterALoanOfOnesOwnChoice()
    {
        auto e = annaShortOfATicket();
        const GameState &s = e->state();
        Command loan = cmd(CommandType::Mortgage, 0);
        loan.args.insert(QStringLiteral("square"), 14);
        QVERIFY(e->apply(loan).ok);
        QVERIFY(s.choices.first().plan.isEmpty());
        QVERIFY(e->apply(choose(0, QStringLiteral("buy"))).ok);
        QCOMPARE(s.players[0].position, 44);
    }

    void aDebtTakesTheDepositOnlyWhereItMayBeWithdrawn()
    {
        // Rule b: on square 50, a lap after the deposit, the bill due is
        // paid from the deposit; all of it taken out brings the interest.
        auto e = makeEngine({{1, 2}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].cash = 1000;
        s.players[0].deposit = 20000;
        s.players[0].depositLap = 0;
        s.players[0].laps = 1;
        s.players[0].billDue = 10000;
        place(*e, 0, 47);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 50);
        QCOMPARE(e->state().players[0].deposit, Money(20000 - 9000));
        QVERIFY(!e->state().players[0].bankrupt);
    }

    void aDebtElsewhereLeavesTheDepositUntilBankruptcy()
    {
        // Not in the bank: the deposit may not be taken out (rule b). With
        // nothing else to pay with Anna goes bankrupt, and Bertil gets the
        // rent from her deposit (rule u).
        auto e = makeEngine({{3, 4}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].cash = 0;
        s.players[0].deposit = 20000;
        s.players[0].depositLap = -1;
        s.players[0].laps = 2;
        s.owners.insert(8, 1);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 8);
        QVERIFY(e->state().players[0].bankrupt);
        QVERIFY(e->state().players[1].cash > 13750);
    }

    void entranceMoneyWaitsForTheOwner()
    {
        // Rule g: Tivoli (22) is the bank's: everyone pays 200 kr into its pool.
        auto e = makeEngine({{3, 3}, {3, 3}});
        e->start();
        place(*e, 0, 16);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().pools.value(22), Money(400));
        QCOMPARE(e->state().players[1].cash, Money(13750 - 200));
        // Bertil buys it and lands there: "då någon stannar", so Anna pays
        // the owned entrance, 2 000 kr, and he collects it all.
        e->stateForTesting().owners.insert(22, 1);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        place(*e, 1, 16);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750 - 200 - 2000));
        QCOMPARE(e->state().players[1].cash, Money(13750 - 200 + 400 + 2000));
        QVERIFY(!e->state().pools.contains(22));
    }

    void inheritedPlotIsFreeButTaxed()
    {
        // Rule j: square 6 goes to the first player there; rent 500 kr; the
        // owner builds only when about to throw, and pays 2 000 kr tax there.
        auto e = makeEngine({{2, 3}, {2, 3}, {2, 3}});
        e->start();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().ownerOf(6), 0);
        QVERIFY(!hasOffer(e->state().builds, QStringLiteral("build"), 6));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(e->state().players[1].cash, Money(13750 - 500));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        QVERIFY(hasOffer(e->state().builds, QStringLiteral("build"), 6));
        Command b = cmd(CommandType::Build, 0);
        b.args.insert(QStringLiteral("square"), 6);
        QVERIFY(e->apply(b).ok);
        place(*e, 0, 1);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 500 - 4000 - 2000));
    }

    // The first event of a type the spy saw, or an empty object.
    static QJsonObject firstEvent(const QSignalSpy &spy, const QString &type)
    {
        for (const QList<QVariant> &ev : spy) {
            const QJsonObject o = ev.first().toJsonObject();
            if (o.value(QStringLiteral("type")).toString() == type)
                return o;
        }
        return {};
    }

    void squareFortyFiveLetsYouDoBusinessFirst()
    {
        // Rule i: on 45 the player may still buy; prison when the turn ends.
        auto e = makeEngine({{2, 3}});
        e->start();
        place(*e, 0, 40);
        QSignalSpy events(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 45);
        const QJsonObject business = firstEvent(events, QStringLiteral("prisonAfterBusiness"));
        QVERIFY(business.contains(QStringLiteral("immune")));
        QCOMPARE(business.value(QStringLiteral("immune")).toBool(), false);
        QVERIFY(hasOffer(e->state().purchases, QStringLiteral("plot"), 8));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QCOMPARE(e->state().players[0].position, 2);
        QCOMPARE(e->state().players[0].skipTurns, 2);
        QCOMPARE(e->state().currentPlayerId(), 1);
    }

    void prisonImmunityCardIsKeptAndUsed()
    {
        auto e = makeEngine({{3, 3}, {2, 3}, {2, 3}});
        e->start();
        e->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("fangelsefri"));
        place(*e, 0, 10);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // Börstips on 16
        QCOMPARE(e->state().players[0].cards, QStringList{QStringLiteral("fangelsefri")});
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        place(*e, 0, 40);
        // The card's id in a string of its own, as from a saved game.
        e->stateForTesting().players[0].cards = {QString::fromLatin1("fangelsefri")};
        QSignalSpy events(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        // On 45 the card is still in hand: it will keep them out.
        QCOMPARE(firstEvent(events, QStringLiteral("prisonAfterBusiness")).value(QStringLiteral("immune")).toBool(), true);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QCOMPARE(e->state().players[0].position, 45);
        QCOMPARE(e->state().players[0].skipTurns, 0);
        QVERIFY(e->state().players[0].cards.isEmpty());
        // Used, it goes to the bottom of the deck, and the event names it.
        QCOMPARE(firstEvent(events, QStringLiteral("prisonAvoided")).value(QStringLiteral("card")).toString(),
                 QStringLiteral("fangelsefri"));
        const QJsonObject deck = e->saveJson().value(QStringLiteral("borstips")).toObject();
        QVERIFY(deck.value(QStringLiteral("held")).toArray().isEmpty());
        QCOMPARE(deck.value(QStringLiteral("cards")).toArray().last().toString(), QStringLiteral("fangelsefri"));
    }

    void noIncomeFromTheBankInPrison()
    {
        // Rule i: Anna is in prison with bond 2; the small draw gives it the
        // top prize (1 + 1), but she gets nothing and keeps the bond.
        auto e = makeEngine({{2, 2}, {1, 1}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].position = 2;
        s.players[0].skipTurns = 2;
        s.players[0].bonds = {QStringLiteral("bond-2")};
        s.currentIndex = 1;
        place(*e, 1, 55);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(e->state().players[1].position, 59);
        QSignalSpy events(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(choose(1, QStringLiteral("skip"))).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750));
        QCOMPARE(e->state().players[0].bonds, QStringList{QStringLiteral("bond-2")});
        // The screens are told it was not paid: with the draw and the win,
        // and no separate "nothing from the bank".
        const QJsonObject draw = firstEvent(events, QStringLiteral("bondDraw"));
        QCOMPARE(draw.value(QStringLiteral("winners")).toArray().at(0).toInt(), 0);
        QVERIFY(draw.value(QStringLiteral("inPrison")).toArray().at(0).toBool());
        QVERIFY(firstEvent(events, QStringLiteral("bondWon")).value(QStringLiteral("inPrison")).toBool());
        QVERIFY(firstEvent(events, QStringLiteral("noBankIncome")).isEmpty());
    }

    void bondNumbersAreWorthWhatTheDrawsPay()
    {
        // Small draw: the sum 10 000, the higher die 5 000, the lower 3 000.
        const QList<Money> prizes{10000, 5000, 3000};
        QCOMPARE(expectedBondPrize(7, prizes), 10000.0 * 6 / 36);
        // No. 6: sum 5/36, higher die 11/36, never the lower die.
        QCOMPARE(expectedBondPrize(6, prizes), (10000.0 * 5 + 5000.0 * 11) / 36);
        // No. 12: the sum of two 6s, and the lower prize for two 1s.
        QCOMPARE(expectedBondPrize(12, prizes), (10000.0 + 3000.0) / 36);
        QVERIFY(expectedBondPrize(6, prizes) > expectedBondPrize(5, prizes));
        QVERIFY(expectedBondPrize(5, prizes) > expectedBondPrize(4, prizes));
        QVERIFY(expectedBondPrize(4, prizes) > expectedBondPrize(7, prizes));
    }

    void goodTimesBondsArePickedByNumber()
    {
        // 53 -> 60 in "Goda tider" (1 + 1 + 5): the others each pick a bond.
        auto e = makeEngine({{1, 1}});
        e->addPlayer(QStringLiteral("Cecilia"), QStringLiteral("boat_green"), false);
        e->start();
        e->stateForTesting().headline = QStringLiteral("goda-tider");
        place(*e, 0, 53);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 60);
        QCOMPARE(e->state().choices.size(), 2);
        const Choice &first = e->state().choices.first();
        QCOMPARE(first.kind, QStringLiteral("buyBond"));
        QCOMPARE(first.player, PlayerId(1));
        QCOMPARE(first.options.size(), 12); // bonds 2–12 and skip
        QCOMPARE(first.data.value(QStringLiteral("numbers")).toObject().value(QStringLiteral("bond-6")).toInt(), 6);
        QCOMPARE(first.bestBond({10000, 5000, 3000}), QStringLiteral("bond-6"));
        const Money cash = e->state().players[1].cash;
        QVERIFY(e->apply(choose(1, QStringLiteral("bond-6"))).ok);
        QCOMPARE(e->state().players[1].bonds, QStringList{QStringLiteral("bond-6")});
        QCOMPARE(e->state().players[1].cash, cash - 50);
        // Cecilia picks among the bonds that are left.
        QVERIFY(!e->state().choices.first().options.contains(QStringLiteral("bond-6")));
        QVERIFY(!e->apply(choose(2, QStringLiteral("bond-6"))).ok);
        QVERIFY(e->apply(choose(2, QStringLiteral("bond-5"))).ok);
        QCOMPARE(e->state().players[2].bonds, QStringList{QStringLiteral("bond-5")});
    }

    void auctionedBondsArePickedOneByOne()
    {
        // 53 -> 60 in "Goda tider" with two bonds left for three players:
        // both are auctioned, and each winner picks from what is left.
        auto e = makeEngine({{1, 1}});
        e->addPlayer(QStringLiteral("Cecilia"), QStringLiteral("boat_green"), false);
        e->start();
        GameState &s = e->stateForTesting();
        s.headline = QStringLiteral("goda-tider");
        for (int n = 2; n <= 10; ++n)
            s.players[0].bonds.append(QStringLiteral("bond-%1").arg(n));
        place(*e, 0, 53);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().phase == Phase::AwaitBids);
        QCOMPARE(e->state().auctionBonds, (QStringList{QStringLiteral("bond-11"), QStringLiteral("bond-12")}));
        const auto bid = [&](PlayerId p, Money amount) {
            Command c = cmd(CommandType::PlaceBid, p);
            c.args.insert(QStringLiteral("amount"), amount);
            return e->apply(c).ok;
        };
        QVERIFY(bid(0, 0) && bid(1, 300) && bid(2, 200));
        QVERIFY(e->state().phase == Phase::AwaitChoice);
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("pickBond"));
        // The computer takes the number worth most: 11 (sum only) beats 12.
        ai::BasicAi bot;
        const auto c = bot.decide(e->state(), e->board(), 1);
        QVERIFY(c);
        QCOMPARE(c->args.value(QStringLiteral("option")).toString(), QStringLiteral("bond-11"));
        QVERIFY(e->apply(choose(1, QStringLiteral("bond-12"))).ok);
        QCOMPARE(e->state().players[1].bonds, QStringList{QStringLiteral("bond-12")});
        // The last bond: no choice for its winner.
        QVERIFY(e->state().phase == Phase::AwaitBids);
        QCOMPARE(e->state().auctionBonds, QStringList{QStringLiteral("bond-11")});
        QVERIFY(bid(0, 0) && bid(1, 0) && bid(2, 100));
        QVERIFY(e->state().phase == Phase::AwaitEndTurn);
        QCOMPARE(e->state().players[2].bonds, QStringList{QStringLiteral("bond-11")});
    }

    void steppingBackFromSquareOneEarnsNoGratuity()
    {
        // 59 -> 1 (Börstips "Två steg"), then two steps back to 60 and 59:
        // into the bank, but not through square 44 (rule o).
        auto e = makeEngine({{1, 1}});
        e->start();
        place(*e, 0, 59);
        e->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("tva-steg"));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 1);
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("moveDirection"));
        QSignalSpy events(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(choose(0, QStringLiteral("back"))).ok);
        QCOMPARE(e->state().players[0].position, 59);
        for (const QList<QVariant> &ev : std::as_const(events))
            QVERIFY(ev.first().toJsonObject().value(QStringLiteral("type")).toString() != QStringLiteral("gratuity"));
    }

    void allOneStepMakesTheDrawerMove()
    {
        // Finanstidningen "Alla ett steg": the drawer must go three steps
        // forward or back, not stay; Börstips "Två steg" may stay.
        auto e = makeEngine({{1, 1}});
        e->start();
        e->putCardOnTopForTesting(DeckType::Finanstidningen, QStringLiteral("alla-ett-steg"));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // square 3
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("moveDirection"));
        QCOMPARE(e->state().choices.first().options, QStringList({QStringLiteral("forward"), QStringLiteral("back")}));
        QVERIFY(!e->apply(choose(0, QStringLiteral("stay"))).ok);
        QVERIFY(e->apply(choose(0, QStringLiteral("forward"))).ok);
        QCOMPARE(e->state().players[0].position, 6);

        auto t = makeEngine({{1, 1}});
        t->start();
        place(*t, 0, 59);
        t->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("tva-steg"));
        QVERIFY(t->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(t->state().choices.first().options.contains(QStringLiteral("stay")));
    }

    void goodTimesAddFiveAndRaiseTheGratuity()
    {
        auto e = makeEngine({{1, 1}, {1, 1}, {2, 2}, {1, 1}});
        e->start();
        e->putCardOnTopForTesting(DeckType::Finanstidningen, QStringLiteral("goda-tider"));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // square 3
        QCOMPARE(e->state().headline, QStringLiteral("goda-tider"));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok); // 2 + 5 from 1
        QCOMPARE(e->state().players[1].position, 8);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        place(*e, 0, 40);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // 4 + 5: 49, on to 59
        QCOMPARE(e->state().players[0].position, 59);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 2000 + 5000));
    }

    void squareFortyFiveDoesAllBusinessBeforePrison()
    {
        // Rule i: on 45 the player does business first, a loan repaid too.
        auto e = makeEngine({{1, 1}, {1, 1}, {3, 3}});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        s.mortgages.insert(8, 1000);
        place(*e, 0, 43);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // 45, gratuity on the way
        QCOMPARE(e->state().players[0].position, 45);
        QVERIFY(e->state().players[0].prisonPending);
        QVERIFY(std::any_of(e->state().purchases.cbegin(), e->state().purchases.cend(),
                            [](const Offer &o) { return o.kind == QStringLiteral("plot"); }));
        Command red = cmd(CommandType::Redeem, 0);
        red.args.insert(QStringLiteral("square"), 8);
        QVERIFY(e->apply(red).ok);
        QVERIFY(e->state().mortgages.isEmpty());
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QCOMPARE(e->state().players[0].position, 2);
    }

    void buildingWithLoansNeverSellsThePlot()
    {
        // Rule b: short of cash, a building can take the suggested loans and
        // sales first; the plot built on is never sold for it.
        auto e = makeEngine({{1, 1}});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        s.owners.insert(9, 0);
        place(*e, 0, 7);
        s.players[0].cash = 100;
        e->refreshOffers();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // 9, past 8
        Command b = cmd(CommandType::Build, 0);
        b.args.insert(QStringLiteral("square"), 8);
        QVERIFY(!e->apply(b).ok); // not without raise
        QVERIFY(!e->state().buildPlans.value(8).isEmpty());
        for (const Offer &o : e->state().buildPlans.value(8))
            QVERIFY(!(o.kind == QStringLiteral("sellPlot") && o.square == 8));
        b.args.insert(QStringLiteral("raise"), true);
        QVERIFY(e->apply(b).ok);
        QCOMPARE(e->state().buildings.value(8), 1);
        QCOMPARE(e->state().ownerOf(8), PlayerId(0));
        QVERIFY(e->state().players[0].cash >= 0);
        QVERIFY(!e->state().mortgages.isEmpty());
    }

    void buildingOnlyOnTheLatestThrowsSquares()
    {
        // Rule a: 42 is passed on the way to 48; it may be built on before
        // the extra throw, not after it.
        auto e = makeEngine({{4, 4}, {1, 1}, {1, 1}});
        e->start();
        e->stateForTesting().owners.insert(42, 0);
        place(*e, 0, 40);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // 48, gratuity on the way
        QCOMPARE(e->state().players[0].position, 48);
        auto offered = [&] {
            return std::any_of(e->state().builds.cbegin(), e->state().builds.cend(),
                               [](const Offer &o) { return o.square == 42; });
        };
        QVERIFY(offered());
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // the extra throw
        QCOMPARE(e->state().players[0].position, 50);
        QVERIFY(!offered());
    }

    void extraThrowInTheBankMayBuyFirst()
    {
        // Square 48 "Gör ett extrakast": in the bank and before throwing
        // again, so the player may buy (rule a).
        auto e = makeEngine({{1, 1}, {1, 2}});
        e->start();
        place(*e, 0, 46);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 48);
        QVERIFY(e->state().phase == Phase::AwaitRoll);
        QVERIFY(std::any_of(e->state().purchases.cbegin(), e->state().purchases.cend(),
                            [](const Offer &o) { return o.kind == QStringLiteral("plot"); }));
    }

    void cardToASquareGoesPastSquareOne()
    {
        // Börstips "Fortsätt till ruta 26" from square 40: round past 60 and
        // on to 26; the lap counts, square 1 is only passed.
        auto e = makeEngine({{1, 1}});
        e->start();
        place(*e, 0, 38);
        const int laps = e->state().players[0].laps;
        e->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("till-ruta-26"));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // square 40
        QCOMPARE(e->state().players[0].position, 26);
        QCOMPARE(e->state().players[0].laps, laps + 1);
    }

    void takingTheTopFinanstidningEndsTheOpenHeadline()
    {
        // Börstips "Tag en Finanstidning": the face-up headline is the top
        // card; it ends, and the deck stays as it is.
        auto e = makeEngine({{1, 1}, {1, 1}});
        e->start();
        place(*e, 0, 14);
        e->stateForTesting().headline = QStringLiteral("kopstopp");
        const QList<Card> before = e->deck(DeckType::Finanstidningen).cards();
        e->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("tag-finanstidning"));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // square 16
        QCOMPARE(e->state().players[0].position, 16);
        QVERIFY(e->state().headline.isEmpty());
        QCOMPARE(e->deck(DeckType::Finanstidningen).cards().first().id, before.first().id);

        // With no headline open, the top card goes to the bottom unread.
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        place(*e, 1, 14);
        e->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("tag-finanstidning"));
        const QString top = e->deck(DeckType::Finanstidningen).cards().first().id;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(e->deck(DeckType::Finanstidningen).cards().last().id, top);
        QVERIFY(e->state().headline.isEmpty());
    }

    void badTimesMoveByTheLowestDie()
    {
        auto e = makeEngine({{1, 1}, {4, 6}});
        e->start();
        e->putCardOnTopForTesting(DeckType::Finanstidningen, QStringLiteral("daliga-tider"));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        e->stateForTesting().players[1].stocks = {QStringLiteral("sagverket-10000")};
        e->refreshOffers();
        QCOMPARE(offerPrice(e->state().sales, QStringLiteral("sellStock"), QStringLiteral("sagverket-10000")), Money(5000));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok); // 4 steps: 5, on to 18
        QCOMPARE(e->state().players[1].position, 18);
    }

    void stockHeadlinesChangeThePrices()
    {
        auto e = makeEngine({{1, 1}});
        e->start();
        e->putCardOnTopForTesting(DeckType::Finanstidningen, QStringLiteral("hausse"));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        e->stateForTesting().players[1].stocks = {QStringLiteral("jarnverket-10000"), QStringLiteral("sagverket-10000")};
        place(*e, 1, 50);
        // Hausse: the bank sells at double and buys back at double, but not the 20 % shares.
        QCOMPARE(offerPrice(e->state().purchases, QStringLiteral("stock"), QStringLiteral("jarnverket-20000-1")), Money(40000));
        QCOMPARE(offerPrice(e->state().sales, QStringLiteral("sellStock"), QStringLiteral("jarnverket-10000")), Money(10000));
        QCOMPARE(offerPrice(e->state().sales, QStringLiteral("sellStock"), QStringLiteral("sagverket-10000")), Money(10000));
        // Baisse: fixed prices for the 10 000 and 20 000 kr shares.
        e->stateForTesting().headline = QStringLiteral("baisse");
        e->refreshOffers();
        QCOMPARE(offerPrice(e->state().purchases, QStringLiteral("stock"), QStringLiteral("jarnverket-20000-1")), Money(15000));
        QCOMPARE(offerPrice(e->state().sales, QStringLiteral("sellStock"), QStringLiteral("jarnverket-10000")), Money(3000));
        // Köpstopp: nothing to buy, unless the player has a site permit, and
        // then what it buys: B shares, A plots and places.
        e->stateForTesting().headline = QStringLiteral("kopstopp");
        e->refreshOffers();
        QVERIFY(!hasOffer(e->state().purchases, QStringLiteral("plot"), 8));
        QVERIFY(!hasStock(e->state().purchases, QStringLiteral("jarnverket-20000-1")));
        e->stateForTesting().players[1].permits = {QStringLiteral("B")};
        e->refreshOffers();
        QVERIFY(!hasOffer(e->state().purchases, QStringLiteral("plot"), 8));
        QVERIFY(hasStock(e->state().purchases, QStringLiteral("jarnverket-20000-1")));
        e->stateForTesting().players[1].permits = {QStringLiteral("A")};
        e->refreshOffers();
        QVERIFY(hasOffer(e->state().purchases, QStringLiteral("plot"), 8));
        QVERIFY(!hasStock(e->state().purchases, QStringLiteral("jarnverket-20000-1")));
    }

    void sitePermitABuysAwayFromTheBank()
    {
        auto e = makeEngine({});
        e->start();
        e->stateForTesting().players[0].permits = {QStringLiteral("A")};
        place(*e, 0, 8);
        QVERIFY(hasOffer(e->state().purchases, QStringLiteral("plot"), 14));
        QVERIFY(!hasStock(e->state().purchases, QStringLiteral("jarnverket-10000")));
        QVERIFY(e->apply(buy(0, 14)).ok);
        // "Tomter": more plots the same turn, before the throw.
        QVERIFY(hasOffer(e->state().purchases, QStringLiteral("plot"), 15));
        QVERIFY(e->apply(buy(0, 15)).ok);
        QCOMPARE(e->state().ownerOf(15), PlayerId(0));
        QCOMPARE(e->state().players[0].permits, QStringList{QStringLiteral("A")});
        // Not for sale while in use.
        Command bid = cmd(CommandType::BidForPermit, 1);
        bid.args.insert(QStringLiteral("permit"), QStringLiteral("A"));
        bid.args.insert(QStringLiteral("seller"), 0);
        bid.args.insert(QStringLiteral("price"), 1000);
        QVERIFY(!e->apply(bid).ok);
    }

    void sitePermitBGoesBackToTheBankWhenTheTurnEnds()
    {
        // Rule h: used once, on one turn: "aktier", so several shares.
        auto e = makeEngine({{1, 2}});
        e->start();
        e->stateForTesting().players[0].permits = {QStringLiteral("B")};
        e->stateForTesting().players[0].cash = 40000;
        place(*e, 0, 8);
        QVERIFY(e->apply(buyStock(0, QStringLiteral("jarnverket-10000"))).ok);
        QVERIFY(e->apply(buyStock(0, QStringLiteral("sagverket-10000"))).ok);
        QCOMPARE(e->state().players[0].permits, QStringList{QStringLiteral("B")});
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        while (e->state().phase == Phase::AwaitChoice)
            QVERIFY(e->apply(choose(e->state().choices.first().player, e->state().choices.first().options.first())).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->state().players[0].permits.isEmpty());
        QVERIFY(e->state().players[0].permitsInUse.isEmpty());
    }

    void sitePermitsBuyOnlyBeforeTheThrow()
    {
        // Rule a's "before the player throws" holds for the permits too;
        // building with permit A stays allowed for the rest of the turn.
        auto e = makeEngine({{4, 4}});
        e->start();
        e->stateForTesting().players[0].permits = {QStringLiteral("A"), QStringLiteral("B")};
        e->stateForTesting().owners.insert(14, 0);
        e->refreshOffers();
        QVERIFY(hasOffer(e->state().purchases, QStringLiteral("plot"), 15));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().phase != Phase::AwaitRoll);
        QVERIFY(!hasOffer(e->state().purchases, QStringLiteral("plot"), 15));
        QVERIFY(!hasStock(e->state().purchases, QStringLiteral("jarnverket-10000")));
        QVERIFY(!e->apply(buy(0, 15)).ok);
        QVERIFY(hasOffer(e->state().builds, QStringLiteral("build"), 14));
        QCOMPARE(e->state().players[0].permits.size(), 2);
    }

    void buildingWithSitePermitABeforeTheThrowReturnsIt()
    {
        // Built with permit A on a plot not passed, before throwing: the
        // permit goes back to the bank when the turn ends.
        auto e = makeEngine({{3, 4}});
        e->start();
        e->stateForTesting().players[0].permits = {QStringLiteral("A")};
        e->stateForTesting().owners.insert(37, 0);
        e->refreshOffers();
        QVERIFY(hasOffer(e->state().builds, QStringLiteral("build"), 37));
        Command b = cmd(CommandType::Build, 0);
        b.args.insert(QStringLiteral("square"), 37);
        QVERIFY(e->apply(b).ok);
        QCOMPARE(e->state().players[0].permitsInUse, QStringList{QStringLiteral("A")});
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        while (e->state().phase == Phase::AwaitChoice)
            QVERIFY(e->apply(choose(e->state().choices.first().player, e->state().choices.first().options.first())).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->state().players[0].permits.isEmpty());
    }

    void buildingThroughByggstoppUsesSitePermitA()
    {
        // Byggstopp spares the holder of site permit A, who then uses it:
        // it goes back to the bank when the turn ends, as on any other use.
        auto e = makeEngine({{4, 4}});
        e->start();
        e->stateForTesting().headline = QStringLiteral("byggstopp");
        e->stateForTesting().players[0].permits = {QStringLiteral("A")};
        e->stateForTesting().owners.insert(14, 0);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        while (e->state().phase == Phase::AwaitChoice)
            QVERIFY(e->apply(choose(e->state().choices.first().player, e->state().choices.first().options.first())).ok);
        QVERIFY(hasOffer(e->state().builds, QStringLiteral("build"), 14));
        Command b = cmd(CommandType::Build, 0);
        b.args.insert(QStringLiteral("square"), 14);
        QVERIFY(e->apply(b).ok);
        QCOMPARE(e->state().players[0].permitsInUse, QStringList{QStringLiteral("A")});
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->state().players[0].permits.isEmpty());
    }

    void buyingThroughKopstoppUsesTheSitePermit()
    {
        // On a bank square in Köpstopp, a share bought with site permit B
        // uses B, and a plot cannot be bought with it; the same with no stop
        // uses no permit.
        auto e = makeEngine({{1, 2}});
        e->start();
        e->stateForTesting().players[0].cash = 30000;
        e->stateForTesting().players[0].permits = {QStringLiteral("B")};
        place(*e, 0, 50);
        QVERIFY(e->apply(buy(0, 8)).ok);
        QVERIFY(e->state().players[0].permitsInUse.isEmpty());
        e->stateForTesting().headline = QStringLiteral("kopstopp");
        e->refreshOffers();
        QVERIFY(!e->apply(buy(0, 14)).ok);
        QVERIFY(e->state().players[0].permitsInUse.isEmpty());
        QVERIFY(e->apply(buyStock(0, QStringLiteral("jarnverket-10000"))).ok);
        QCOMPARE(e->state().players[0].permitsInUse, QStringList{QStringLiteral("B")});
    }

    void koncernenForcesTheSaleOfTheIndustrialPlots()
    {
        // Rule v: Anna has the 100 000 kr share and the Sawmill (41); Bertil
        // has a factory on the Paper mill (42). Both must sell to the bank.
        auto e = makeEngine({{1, 1}});
        e->start();
        GameState &s = e->stateForTesting();
        s.players[0].stocks = {QStringLiteral("koncernen-100000")};
        s.players[0].cash = 100000;
        s.owners.insert(41, 0);
        s.owners.insert(42, 1);
        s.buildings.insert(42, 1);
        place(*e, 0, 50);
        QVERIFY(hasOffer(e->state().purchases, QStringLiteral("group"), 41));
        QVERIFY(e->apply(buy(0, 41)).ok);
        QCOMPARE(e->state().groupOwner, 0);
        QCOMPARE(e->state().players[0].cash, Money(100000 + 10000 - 50000));
        QCOMPARE(e->state().players[1].cash, Money(13750 + 20000));
        for (int sq : {41, 42, 43})
            QCOMPARE(e->state().ownerOf(sq), 0);
        QVERIFY(!e->state().buildings.contains(42));
        // Rent is now per plot from the Koncernen deed.
        QCOMPARE(e->rentFor(e->state().players[1], 42), Money(10000));
    }

    void billFallsDueOnFiftyAfterSixty()
    {
        auto e = makeEngine({{2, 2}, {2, 3}, {2, 2}});
        e->start();
        e->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("arvt-10000"));
        GameState &s = e->stateForTesting();
        s.players[0].bill = 10000;
        place(*e, 0, 57);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok); // past 60, stops on 1
        QCOMPARE(e->state().players[0].position, 1);
        QCOMPARE(e->state().players[0].billDue, Money(10000));
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        const Money before = e->state().players[0].cash;
        place(*e, 0, 46);
        QSignalSpy events(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 50);
        QCOMPARE(e->state().players[0].cash, before - 10000);
        QCOMPARE(e->state().players[0].billDue, Money(0));
        // The payment tells the square it is for, so that clients can say why.
        bool told = false;
        for (const QList<QVariant> &args : events) {
            const QJsonObject ev = args.first().toJsonObject();
            if (ev.value(QStringLiteral("type")).toString() == QLatin1StringView("cashTransferred")
                && ev.value(QStringLiteral("reason")).toString() == QLatin1StringView("bill"))
                told = ev.value(QStringLiteral("square")).toInt() == 50 && ev.value(QStringLiteral("amount")).toInteger() == 10000;
        }
        QVERIFY(told);
    }

    void propertyTaxSendsOwnersToFifty()
    {
        auto e = makeEngine({{1, 1}, {1, 1}});
        e->start();
        e->putCardOnTopForTesting(DeckType::Finanstidningen, QStringLiteral("fastighetsskatt"));
        e->stateForTesting().owners.insert(8, 0);
        e->stateForTesting().buildings.insert(8, 1);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 50);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 2000 - 4000));
        QCOMPARE(e->state().players[1].position, 1);
        QCOMPARE(e->state().players[1].cash, Money(13750));
    }

    // --- Step 5: the cartel ------------------------------------------------

    void cartelFormsAgainstTheLeader()
    {
        auto e = makeEngine({{3, 4}});
        e->addPlayer(QStringLiteral("Cecilia"), QStringLiteral("boat_green"), false);
        e->start();
        e->stateForTesting().players[0].stocks = {QStringLiteral("koncernen-100000")};
        e->stateForTesting().players[2].stocks = {QStringLiteral("sagverket-10000")};
        e->refreshOffers();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().phase == Phase::AwaitChoice);
        QCOMPARE(e->state().choices.size(), 2);
        QCOMPARE(e->state().choices.first().kind, QStringLiteral("joinCartel"));
        QVERIFY(e->apply(choose(1, QStringLiteral("join"))).ok);
        QVERIFY(e->apply(choose(2, QStringLiteral("join"))).ok);
        const Cartel &k = e->state().cartel;
        QVERIFY(k.active());
        QCOMPARE(k.members, (QList<PlayerId>{1, 2}));
        QCOMPARE(k.target, 0);
        QCOMPARE(k.salary, Money(1000));
        const Player &d = e->state().players[static_cast<std::size_t>(k.director)];
        const Player &m = e->state().players[static_cast<std::size_t>(k.director == 1 ? 2 : 1)];
        QCOMPARE(d.cash, Money(2 * 13750 - 1000));
        QCOMPARE(d.stocks, QStringList{QStringLiteral("sagverket-10000")});
        QCOMPARE(m.cash, Money(0));
        QVERIFY(m.stocks.isEmpty());
        QVERIFY(e->state().phase == Phase::AwaitEndTurn);
    }

    void noCartelWithoutTwoMembers()
    {
        auto e = makeEngine({{3, 4}});
        e->addPlayer(QStringLiteral("Cecilia"), QStringLiteral("boat_green"), false);
        e->start();
        e->stateForTesting().players[0].stocks = {QStringLiteral("koncernen-100000")};
        e->refreshOffers();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->apply(choose(1, QStringLiteral("join"))).ok);
        QVERIFY(e->apply(choose(2, QStringLiteral("stayOut"))).ok);
        QVERIFY(!e->state().cartel.active());
        // Not asked again about the same player.
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->state().choices.isEmpty());
    }

    void cartelMembersShareOneTill()
    {
        // Anna owns Rådhusgatan: Bertil's rent comes out of the cartel's money.
        auto e = makeCartel({{3, 4}});
        e->stateForTesting().owners.insert(8, 0);
        const PlayerId director = e->state().cartel.director;
        const Money before = e->state().players[static_cast<std::size_t>(director)].cash;
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QCOMPARE(e->state().players[static_cast<std::size_t>(director)].cash, before - 500);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 500));
        // Only the director does business.
        place(*e, 1, 50);
        QCOMPARE(e->state().purchases.isEmpty(), director != 1);
    }

    void cartelIsDissolvedAfterTheDirectorsSecondLap()
    {
        auto e = makeCartel({{2, 2}});
        GameState &s = e->stateForTesting();
        const PlayerId director = s.cartel.director;
        s.players[static_cast<std::size_t>(director)].laps = s.cartel.startLaps + 1;
        s.players[static_cast<std::size_t>(director)].stocks = {QStringLiteral("sagverket-10000")};
        s.owners.insert(14, director); // bought by the cartel
        s.cartel.plots = {14};
        s.currentIndex = director;
        s.phase = Phase::AwaitRoll;
        e->putCardOnTopForTesting(DeckType::Borstips, QStringLiteral("arvt-10000"));
        place(*e, director, 57);
        QVERIFY(e->apply(cmd(CommandType::RollDice, director)).ok); // past 60 to 1
        QVERIFY(!e->state().cartel.active());
        QVERIFY(e->state().cartel.used);
        // 26 500 kr + 10 000 kr inherited + 10 000 kr for the share + 4 000 kr
        // loan value for Strandvägen (residential plots are not bought back).
        const Money share = (2 * 13750 - 1000 + 10000 + 10000 + 4000) / 2;
        for (PlayerId id : {1, 2}) {
            const Player &m = e->state().players[static_cast<std::size_t>(id)];
            QCOMPARE(m.cash, share + (id == director ? 1000 : 0));
            QCOMPARE(m.position, 1);
            QVERIFY(m.stocks.isEmpty());
        }
        QCOMPARE(e->state().ownerOf(14), NoPlayer);
    }

    void aBankruptCartelTakesAllItsMembers()
    {
        // Anna has a house on Rådhusgatan (5 000 kr); the cartel has only the salary.
        auto e = makeCartel({{3, 4}});
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        s.buildings.insert(8, 1);
        s.players[static_cast<std::size_t>(s.cartel.director)].cash = 0;
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QVERIFY(e->state().players[1].bankrupt);
        QVERIFY(e->state().players[2].bankrupt);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 1000));
        QVERIFY(e->state().phase == Phase::GameOver);
        QCOMPARE(e->state().winner, 0);
    }

    // Every level plays whole games to the end, and the engine accepts every
    // command, including the careless ones.
    void decksAreShuffledForEveryGame()
    {
        // Both decks start each game in a new order: one game's seed is not another's.
        const auto ids = [](const Deck &d) {
            QStringList l;
            for (const Card &c : d.cards())
                l.append(c.id);
            return l;
        };
        const auto unshuffled = GameEngine::createDefault(Rules(), 1);
        QSet<QString> seen;
        for (quint32 seed = 1; seed <= 6; ++seed) {
            auto e = GameEngine::createDefault(Rules(), seed);
            e->addPlayer(QStringLiteral("Anna"), QStringLiteral("car_blue"), false);
            e->addPlayer(QStringLiteral("Bertil"), QStringLiteral("train_red"), false);
            e->start();
            for (DeckType t : {DeckType::Finanstidningen, DeckType::Borstips}) {
                const QStringList order = ids(e->deck(t));
                QCOMPARE(order.size(), ids(unshuffled->deck(t)).size());
                QVERIFY(order != ids(unshuffled->deck(t)));
                seen.insert(order.join(QLatin1Char(',')));
            }
        }
        QCOMPARE(seen.size(), 12);
    }

    void orderOfPlayIsDrawnByLot()
    {
        QSet<PlayerId> starters;
        for (quint32 seed = 1; seed <= 20; ++seed) {
            Rules rules;
            auto e = GameEngine::createDefault(rules, seed);
            for (const char *name : {"Anna", "Bertil", "Cecilia"})
                e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), false);
            e->start();
            QList<PlayerId> order = e->state().order;
            QCOMPARE(e->state().currentPlayerId(), order.first());
            starters.insert(order.first());
            std::sort(order.begin(), order.end());
            QCOMPARE(order, (QList<PlayerId>{0, 1, 2}));
        }
        QVERIFY(starters.size() > 1);
    }

    void bankPurchasesOnlyBeforeThrowing()
    {
        // Rule a: on the bank squares, but before the throw.
        auto e = makeEngine({{1, 1}});
        e->start();
        place(*e, 0, 50);
        QVERIFY(hasOffer(e->state().purchases, QStringLiteral("plot"), 14));
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 52);
        QVERIFY(!hasOffer(e->state().purchases, QStringLiteral("plot"), 14));
        QVERIFY(!e->apply(buy(0, 14)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 1)).ok);
        QVERIFY(e->apply(buy(0, 14)).ok);
    }

    void loansAndSalesAtAnyTime()
    {
        // Rule b: loans and sales also out of turn.
        auto e = makeEngine({});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 1);
        s.players[1].stocks = {QStringLiteral("jarnverket-10000")};
        e->refreshOffers();
        QVERIFY(hasOffer(e->state().bankDeals.value(1), QStringLiteral("mortgage"), 8));
        Command m = cmd(CommandType::Mortgage, 1);
        m.args.insert(QStringLiteral("square"), 8);
        QVERIFY(e->apply(m).ok);
        QCOMPARE(e->state().players[1].cash, Money(13750 + 2000));
        Command sell = cmd(CommandType::SellToBank, 1);
        sell.args.insert(QStringLiteral("stock"), QStringLiteral("jarnverket-10000"));
        QVERIFY(e->apply(sell).ok);
        QVERIFY(e->state().players[1].stocks.isEmpty());
        QCOMPARE(e->state().currentPlayerId(), 0);
    }

    void buildsOnAMortgagedPlot()
    {
        auto e = makeEngine({{1, 2}});
        e->start();
        GameState &s = e->stateForTesting();
        s.owners.insert(8, 0);
        e->refreshOffers();
        const Money plain = e->mortgageValue(8);
        s.mortgages.insert(8, plain);
        place(*e, 0, 5);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(hasOffer(e->state().builds, QStringLiteral("build"), 8));
        Command b = cmd(CommandType::Build, 0);
        b.args.insert(QStringLiteral("square"), 8);
        QVERIFY(e->apply(b).ok);
        // The house can be mortgaged too, but not in the turn it was built
        // (house rule), not even for a debt.
        QVERIFY(!hasOffer(e->state().loans, QStringLiteral("mortgage"), 8));
        e->setSettlesOwnDebts(0, true);
        s.players[0].cash = -500;
        Debt d;
        d.player = 0;
        d.reason = QStringLiteral("tax");
        s.debts.append(d);
        e->refreshOffers();
        QVERIFY(!hasOffer(e->state().loans, QStringLiteral("mortgage"), 8));
        s.debts.clear();
        s.players[0].cash = 0;
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);
        QVERIFY(hasOffer(e->state().bankDeals.value(0), QStringLiteral("mortgage"), 8));
        Command m = cmd(CommandType::Mortgage, 0);
        m.args.insert(QStringLiteral("square"), 8);
        QVERIFY(e->apply(m).ok);
        QCOMPARE(e->state().mortgages.value(8), e->mortgageValue(8));
        QVERIFY(e->mortgageValue(8) > plain);
    }

    void sitePermitsCanBeBoughtFromTheirOwner()
    {
        // Rule h: a player bids for another player's permit; the owner decides.
        auto e = makeEngine({});
        e->start();
        e->stateForTesting().players[0].permits = {QStringLiteral("A")};
        e->refreshOffers();
        Command bid = cmd(CommandType::BidForPermit, 1);
        bid.args.insert(QStringLiteral("permit"), QStringLiteral("A"));
        bid.args.insert(QStringLiteral("seller"), 0);
        bid.args.insert(QStringLiteral("price"), 1500);
        QVERIFY(e->apply(bid).ok); // out of turn
        QVERIFY(e->state().phase == Phase::AwaitChoice);
        QVERIFY(!e->apply(choose(1, QStringLiteral("sell"))).ok);
        QVERIFY(e->apply(choose(0, QStringLiteral("refuse"))).ok);
        QCOMPARE(e->state().players[0].permits, QStringList{QStringLiteral("A")});
        QVERIFY(e->state().phase == Phase::AwaitRoll);
        QVERIFY(e->apply(bid).ok);
        QVERIFY(e->apply(choose(0, QStringLiteral("sell"))).ok);
        QCOMPARE(e->state().players[1].permits, QStringList{QStringLiteral("A")});
        QVERIFY(e->state().players[0].permits.isEmpty());
        QCOMPARE(e->state().players[0].cash, Money(13750 + 1500));
        QCOMPARE(e->state().players[1].cash, Money(13750 - 1500));
        // Not one the other player does not have, nor more than you can pay.
        QVERIFY(!e->apply(bid).ok);
        Command big = cmd(CommandType::BidForPermit, 0);
        big.args.insert(QStringLiteral("permit"), QStringLiteral("A"));
        big.args.insert(QStringLiteral("seller"), 1);
        big.args.insert(QStringLiteral("price"), 999999);
        QVERIFY(!e->apply(big).ok);
    }

    void prisonFreeCardGoesToTheHighestBidder()
    {
        auto e = makeEngine({});
        e->addPlayer(QStringLiteral("Cecilia"), QStringLiteral("boat_green"), false);
        e->start();
        e->stateForTesting().players[0].cards = {QStringLiteral("fangelsefri")};
        e->refreshOffers();
        Command sell = cmd(CommandType::AuctionCard, 0);
        sell.args.insert(QStringLiteral("card"), QStringLiteral("fangelsefri"));
        QVERIFY(e->apply(sell).ok);
        QVERIFY(e->state().phase == Phase::AwaitBids);
        QCOMPARE(e->state().auctionBidders, (QList<PlayerId>{1, 2}));
        Command bid = cmd(CommandType::PlaceBid, 1);
        bid.args.insert(QStringLiteral("amount"), 800);
        QVERIFY(e->apply(bid).ok);
        bid.player = 2;
        bid.args.insert(QStringLiteral("amount"), 1200);
        QVERIFY(e->apply(bid).ok);
        QCOMPARE(e->state().players[2].cards, QStringList{QStringLiteral("fangelsefri")});
        QVERIFY(e->state().players[0].cards.isEmpty());
        QCOMPARE(e->state().players[0].cash, Money(13750 + 1200));
        QCOMPARE(e->state().players[2].cash, Money(13750 - 1200));
        QVERIFY(e->state().phase == Phase::AwaitRoll);
    }

    void everyLevelPlaysWholeGames_data()
    {
        QTest::addColumn<QString>("level");
        QTest::addColumn<quint32>("seed");
        for (const QString &level : ai::levelIds()) {
            // Hard and Expert look ahead and are slow in a debug build: one game, one seat.
            const bool slow = level == QLatin1StringView("hard") || level == QLatin1StringView("expert");
            const QList<quint32> seeds = slow ? QList<quint32>{5u} : QList<quint32>{5u, 23u, 1000u};
            for (quint32 seed : seeds)
                QTest::addRow("%s, seed %u", qPrintable(level), seed) << level << seed;
        }
    }

    void everyLevelPlaysWholeGames()
    {
        QFETCH(QString, level);
        QFETCH(quint32, seed);
        const auto l = ai::levelFromString(level);
        QVERIFY(l.has_value());
        Rules rules;
        auto e = GameEngine::createDefault(rules, seed);
        QList<std::shared_ptr<ai::AiStrategy>> bots;
        // The slow levels that look ahead take one seat, Normal the others.
        const bool slow = *l == ai::Level::Hard || *l == ai::Level::Expert;
        for (int i = 0; i < 3; ++i) {
            e->addPlayer(QStringLiteral("P%1").arg(i), QStringLiteral("car_blue"), true);
            bots.append(ai::createAi(slow && i > 0 ? ai::Level::Normal : *l, seed + static_cast<quint32>(i)));
        }
        e->start();
        for (int n = 0; n < 50000 && e->state().phase != Phase::GameOver; ++n) {
            const PlayerId id = e->state().actor();
            const auto c = bots.at(id)->decide(*e, id);
            QVERIFY(c.has_value());
            const auto r = e->apply(*c);
            QVERIFY2(r.ok, qPrintable(r.error));
        }
        QVERIFY(e->state().phase == Phase::GameOver);
    }

    void cloneIsAnIndependentCopy()
    {
        Rules rules;
        auto e = GameEngine::createDefault(rules, 3);
        for (const char *name : {"Anna", "Bertil", "Cecilia"})
            e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), true);
        e->start();
        ai::BasicAi bot;
        for (int i = 0; i < 150 && e->state().phase != Phase::GameOver; ++i)
            QVERIFY(e->apply(*bot.decide(e->state(), e->board(), e->state().actor())).ok);
        QVERIFY(e->state().phase != Phase::GameOver);

        // An exact copy plays on exactly like the original, given the same dice.
        auto copy = e->clone(77);
        QCOMPARE(copy->state().toJson(), e->state().toJson());
        auto twin = e->clone(77);
        for (int i = 0; i < 200 && copy->state().phase != Phase::GameOver; ++i) {
            const auto c = bot.decide(copy->state(), copy->board(), copy->state().actor());
            QVERIFY(copy->apply(*c).ok);
            QVERIFY(twin->apply(*c).ok);
        }
        QCOMPARE(copy->state().toJson(), twin->state().toJson());
        // ... and leaves the original as it was.
        QVERIFY(copy->state().toJson() != e->state().toJson());

        // Made for a player, the decks are shuffled again: no peeking at the next card.
        auto view = e->clone(77, 0);
        QCOMPARE(view->state().toJson(), e->state().toJson());
        const auto order = [](const GameEngine &g, DeckType t) {
            QStringList ids;
            for (const Card &c : g.deck(t).cards())
                ids.append(c.id);
            return ids;
        };
        QVERIFY(order(*view, DeckType::Borstips) != order(*e, DeckType::Borstips)
                || order(*view, DeckType::Finanstidningen) != order(*e, DeckType::Finanstidningen));
    }

    void savedGameIsRestoredExactly()
    {
        Rules rules;
        rules.maxPlayers = 5;
        auto e = GameEngine::createDefault(rules, 8);
        for (const char *name : {"Anna", "Bertil", "Cecilia"})
            e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), true);
        e->start();
        ai::BasicAi bot;
        for (int i = 0; i < 300 && e->state().phase != Phase::GameOver; ++i)
            QVERIFY(e->apply(*bot.decide(e->state(), e->board(), e->state().actor())).ok);
        QVERIFY(e->state().phase != Phase::GameOver);

        // Through text, as on disk.
        const QJsonObject save = QJsonDocument::fromJson(QJsonDocument(e->saveJson()).toJson()).object();
        QString error;
        auto loaded = GameEngine::restore(save, 77, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY2(loaded->saveJson() == e->saveJson(), qPrintable(saveDiff(loaded->saveJson(), e->saveJson())));
        QCOMPARE(loaded->rules().maxPlayers, 5);

        // It plays on exactly like the original, given the same dice.
        auto twin = e->clone(77);
        for (int i = 0; i < 300 && loaded->state().phase != Phase::GameOver; ++i) {
            const auto c = bot.decide(loaded->state(), loaded->board(), loaded->state().actor());
            QVERIFY(loaded->apply(*c).ok);
            QVERIFY(twin->apply(*c).ok);
        }
        QVERIFY2(loaded->saveJson() == twin->saveJson(), qPrintable(saveDiff(loaded->saveJson(), twin->saveJson())));

        // A save from another version of the cards, or none at all, is refused.
        QJsonObject wrong = save;
        wrong.insert(QStringLiteral("borstips"), QJsonObject{{QStringLiteral("cards"), QJsonArray{QStringLiteral("x")}}});
        QVERIFY(!GameEngine::restore(wrong, 1, &error));
        QVERIFY(!GameEngine::restore(QJsonObject{}, 1, &error));
    }

    // Throughout whole games, every command listed as legal is accepted, the
    // player the game waits for always has one, and what the basic player
    // does is among them.
    void legalCommandsAreAccepted_data()
    {
        QTest::addColumn<quint32>("seed");
        for (quint32 seed : {2u, 17u, 99u})
            QTest::addRow("seed %u", seed) << seed;
    }

    void legalCommandsAreAccepted()
    {
        QFETCH(quint32, seed);
        Rules rules;
        auto e = GameEngine::createDefault(rules, seed);
        for (const char *name : {"Anna", "Bertil", "Cecilia"})
            e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), true);
        e->start();
        ai::BasicAi bot;
        QSet<CommandType> seen;
        for (int step = 0; step < 50000 && e->state().phase != Phase::GameOver; ++step) {
            const PlayerId actor = e->state().actor();
            const QList<Command> legal = e->legalCommands(actor);
            QVERIFY2(!legal.isEmpty(), qPrintable(QStringLiteral("nothing legal in %1").arg(toString(e->state().phase))));
            for (const Player &p : e->state().players) {
                if (p.id != actor && e->state().phase != Phase::AwaitBids)
                    QVERIFY(e->legalCommands(p.id).isEmpty());
            }
            if (step % 4 == 0) {
                for (const Command &c : legal) {
                    seen.insert(c.type);
                    auto copy = e->clone(seed);
                    const auto r = copy->apply(c);
                    QVERIFY2(r.ok, qPrintable(QStringLiteral("%1 %2 refused in %3: %4")
                                                  .arg(toString(c.type), QString::fromUtf8(QJsonDocument(c.args).toJson(QJsonDocument::Compact)),
                                                       toString(e->state().phase), r.error)));
                }
            }
            const auto c = bot.decide(e->state(), e->board(), actor);
            QVERIFY(c.has_value());
            QVERIFY2(std::any_of(legal.cbegin(), legal.cend(), [&](const Command &l) { return l.type == c->type; }),
                     qPrintable(toString(c->type)));
            QVERIFY(e->apply(*c).ok);
        }
        QVERIFY(e->state().phase == Phase::GameOver);
        for (CommandType t : {CommandType::RollDice, CommandType::EndTurn, CommandType::BuyProperty, CommandType::Build,
                              CommandType::BuyStock, CommandType::Choose})
            QVERIFY2(seen.contains(t), qPrintable(toString(t)));
    }

    void featuresHaveAFixedLayout()
    {
        Rules rules;
        auto e = GameEngine::createDefault(rules, 11);
        for (const char *name : {"Anna", "Bertil", "Cecilia", "David"})
            e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), true);
        e->start();
        const ai::FeatureEncoder encoder(*e);
        QVERIFY(encoder.size() > 500);
        ai::BasicAi bot;
        for (int step = 0; step < 3000 && e->state().phase != Phase::GameOver; ++step) {
            if (step % 50 == 0) {
                for (const Player &p : e->state().players) {
                    const std::vector<float> f = encoder.encode(*e, p.id);
                    QCOMPARE(static_cast<int>(f.size()), encoder.size());
                    for (float v : f)
                        QVERIFY(std::isfinite(v) && v >= -5.0f && v <= 5.0f);
                }
                // Each player sees the game from their own seat.
                const PlayerId now = e->state().currentPlayerId();
                const PlayerId next = e->state().playerAt(e->state().currentIndex + 1);
                QVERIFY(encoder.encode(*e, now) != encoder.encode(*e, next));
            }
            QVERIFY(e->apply(*bot.decide(e->state(), e->board(), e->state().actor())).ok);
        }
    }

    void networkRoundTrips()
    {
        const ai::ValueNetwork net(20, 6, 3);
        QVERIFY(net.isValid());
        std::vector<float> x(20, 0.0f);
        x[2] = 1.0f;
        x[7] = -0.5f;
        const float v = net.evaluate(x);
        QVERIFY(v > 0.0f && v < 1.0f);
        const auto copy = ai::ValueNetwork::fromJson(net.toJson());
        QVERIFY(copy.has_value());
        QVERIFY(std::abs(copy->evaluate(x) - v) < 1e-4f); // weights are saved to five decimals
        QVERIFY(!ai::ValueNetwork::fromJson(QJsonObject{{QStringLiteral("inputs"), 20}}).has_value());

        // Training moves the estimate towards the target.
        ai::ValueNetwork learner(20, 6, 3);
        for (int i = 0; i < 200; ++i)
            learner.train(x, 1.0f, 0.05f);
        QVERIFY(learner.evaluate(x) > 0.9f);
    }

    // Even with an untrained network, the neural player only issues legal
    // commands and keeps the game moving: it cannot undo its own business
    // in a turn or go round in circles.
    void neuralAiKeepsTheGameMoving()
    {
        Rules rules;
        auto e = GameEngine::createDefault(rules, 77);
        for (const char *name : {"Anna", "Bertil"})
            e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), true);
        e->start();
        const ai::FeatureEncoder encoder(*e);
        auto net = std::make_shared<const ai::ValueNetwork>(encoder.size(), 8, 5);
        ai::NeuralAi neural(net, {}, 9);
        ai::BasicAi basic;
        QVERIFY(!neural.decide(e->state(), e->board(), 0).has_value()); // needs the engine
        int business = 0;
        int lastTurn = 0;
        for (int step = 0; step < 4000 && e->state().phase != Phase::GameOver; ++step) {
            const PlayerId id = e->state().actor();
            const auto c = id == 0 ? neural.decide(*e, id) : basic.decide(e->state(), e->board(), id);
            QVERIFY(c.has_value());
            if (id == 0 && e->state().turn == lastTurn && c->type != CommandType::RollDice && c->type != CommandType::EndTurn
                && c->type != CommandType::Choose && c->type != CommandType::PlaceBid && c->type != CommandType::DeclineProperty)
                QVERIFY2(++business <= 13, "too much business in one turn");
            if (e->state().turn != lastTurn) {
                lastTurn = e->state().turn;
                business = 0;
            }
            const auto r = e->apply(*c);
            QVERIFY2(r.ok, qPrintable(r.error));
        }
        QVERIFY(e->state().phase == Phase::GameOver || e->state().turn > 100);
        const float v = neural.value(*e, 0);
        QVERIFY(v >= 0.0f && v <= 1.0f);
    }

    // Looking ahead over the dice (Expert) also plays only legal commands
    // and leaves the game it looks at untouched.
    void lookaheadLeavesTheGameAlone()
    {
        Rules rules;
        auto e = GameEngine::createDefault(rules, 31);
        for (const char *name : {"Anna", "Bertil", "Cecilia"})
            e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), true);
        e->start();
        const ai::FeatureEncoder encoder(*e);
        auto net = std::make_shared<const ai::ValueNetwork>(encoder.size(), 8, 6);
        ai::NeuralAi::Options o;
        o.lookahead = 3;
        o.window = 1.0f; // play out the whole shortlist every time
        ai::NeuralAi expert(net, o, 4, std::make_shared<ai::BasicAi>());
        QCOMPARE(expert.name(), QStringLiteral("expert"));
        ai::BasicAi basic;
        for (int step = 0; step < 1500 && e->state().phase != Phase::GameOver; ++step) {
            const PlayerId id = e->state().actor();
            std::optional<Command> c;
            if (id == 0) {
                const QJsonObject before = e->state().toJson();
                c = expert.decide(*e, id);
                QCOMPARE(e->state().toJson(), before);
            } else {
                c = basic.decide(e->state(), e->board(), id);
            }
            QVERIFY(c.has_value());
            const auto r = e->apply(*c);
            QVERIFY2(r.ok, qPrintable(r.error));
        }
        const float v = expert.value(*e, 0);
        QVERIFY(v >= 0.0f && v <= 1.0f);
    }

    void levelIdsRoundTrip()
    {
        QCOMPARE(ai::levelIds().first(), QStringLiteral("easy"));
        for (const QString &id : ai::levelIds())
            QCOMPARE(ai::toString(*ai::levelFromString(id)), id);
        QVERIFY(!ai::levelFromString(QStringLiteral("godlike")).has_value());
        QCOMPARE(ai::toString(ai::DefaultLevel), QStringLiteral("normal"));
        // The bundled network makes the strongest levels available.
        QCOMPARE(ai::levelIds(), (QStringList{QStringLiteral("easy"), QStringLiteral("normal"), QStringLiteral("hard"),
                                              QStringLiteral("expert")}));
    }

    void basicAiPlaysWholeTurns_data()
    {
        QTest::addColumn<quint32>("seed");
        QTest::addColumn<bool>("leader"); // Anna starts with the 100 000 kr share: a cartel
        for (quint32 seed : {1u, 2u, 3u, 42u, 1000u, 31337u})
            QTest::addRow("seed %u", seed) << seed << false;
        for (quint32 seed : {7u, 8u, 9u, 10u})
            QTest::addRow("cartel, seed %u", seed) << seed << true;
    }

    void basicAiPlaysWholeTurns()
    {
        QFETCH(quint32, seed);
        QFETCH(bool, leader);
        Rules rules;
        auto e = GameEngine::createDefault(rules, seed);
        for (const char *name : {"Anna", "Bertil", "Cecilia"})
            e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), true);
        e->start();
        if (leader) {
            e->stateForTesting().players[0].stocks = {QStringLiteral("koncernen-100000")};
            e->refreshOffers();
        }
        ai::BasicAi bot;
        QHash<QString, int> counts;
        connect(e.get(), &GameEngine::eventOccurred, this,
                [&](const QJsonObject &ev) { ++counts[ev.value(QStringLiteral("type")).toString()]; });
        int commands = 0;
        for (; commands < 4000 && e->state().phase != Phase::GameOver; ++commands) {
            const GameState &s = e->state();
            const PlayerId id = s.phase == Phase::AwaitBids  ? s.auctionBidders.constFirst()
                : s.phase == Phase::AwaitChoice             ? s.choices.constFirst().player
                                                            : s.currentPlayerId();
            const auto c = bot.decide(s, e->board(), id);
            QVERIFY(c.has_value());
            const auto r = e->apply(*c);
            QVERIFY2(r.ok, qPrintable(r.error));
        }
        QVERIFY(counts.value(QStringLiteral("propertyBought")) + counts.value(QStringLiteral("stockBought")) > 0);
        QCOMPARE(counts.value(QStringLiteral("ruleNotImplemented")), 0);
    }
};

QTEST_GUILESS_MAIN(TestEngine)
#include "tst_engine.moc"
