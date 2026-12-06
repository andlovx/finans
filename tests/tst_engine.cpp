#include "ai/basicai.h"
#include "core/engine.h"

#include <QSignalSpy>

#include <algorithm>
#include <QTest>

using namespace finans;

namespace {
std::unique_ptr<GameEngine> makeEngine(QList<QList<int>> rolls)
{
    Rules rules;
    rules.lapBeforeCards = false;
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

bool hasOffer(const QList<Offer> &offers, const QString &kind, int square)
{
    return std::any_of(offers.cbegin(), offers.cend(),
                       [&](const Offer &o) { return o.kind == kind && o.square == square; });
}

bool hasStock(const QList<Offer> &offers, const QString &id)
{
    return std::any_of(offers.cbegin(), offers.cend(), [&](const Offer &o) { return o.stock == id; });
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

    void rentComesFromTheDeed()
    {
        // Anna owns Rådhusgatan (8): 500 kr unbuilt, 5 000 kr with a house.
        auto e = makeEngine({{2, 2}, {3, 4}, {2, 2}, {3, 4}});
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

    void moveToSquareChains()
    {
        // 1 -> 5 "Fortsätt till ruta 18" -> Måleri.
        auto e = makeEngine({{2, 2}});
        e->start();
        QSignalSpy moved(e.get(), &GameEngine::eventOccurred);
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 18);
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
        Command m = cmd(CommandType::Mortgage, 0);
        m.args.insert(QStringLiteral("square"), 8);
        QVERIFY(e->apply(m).ok);
        QCOMPARE(e->state().players[0].cash, Money(13750 + 4000));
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
        QCOMPARE(e->state().players[0].cash, Money(13750 + 10000));
        QCOMPARE(e->state().players[0].bonds, QStringList{QStringLiteral("bond-5")});
        QCOMPARE(e->state().players[1].cash, Money(13750 + 3000));
        QVERIFY(e->state().players[1].bonds.isEmpty());
        QVERIFY(e->state().bondPurchase);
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
        QCOMPARE(e->state().players[1].cash, Money(13750 + 3000));
    }

    void bondAuctionGoesToTheHighestSealedBid()
    {
        // 40 -> 46: gratuity throw 1 + 1, then everyone bids.
        auto e = makeEngine({{3, 3}, {1, 1}});
        e->start();
        e->stateForTesting().players[0].position = 40;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QVERIFY(e->state().phase == Phase::AwaitBids);
        QCOMPARE(e->state().auctionBond, QStringLiteral("bond-2"));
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
        QVERIFY(e->state().phase == Phase::AwaitEndTurn);
        QCOMPARE(e->state().players[1].bonds, QStringList{QStringLiteral("bond-2")});
        QCOMPARE(e->state().players[1].cash, Money(13750 - 1500));
        QCOMPARE(e->state().players[0].cash, Money(13750 + 2000));
    }

    void basicAiPlaysWholeTurns_data()
    {
        QTest::addColumn<quint32>("seed");
        for (quint32 seed : {1u, 2u, 3u, 42u, 1000u, 31337u})
            QTest::addRow("seed %u", seed) << seed;
    }

    void basicAiPlaysWholeTurns()
    {
        QFETCH(quint32, seed);
        Rules rules;
        auto e = GameEngine::createDefault(rules, seed);
        for (const char *name : {"Anna", "Bertil", "Cecilia"})
            e->addPlayer(QString::fromLatin1(name), QStringLiteral("car_blue"), true);
        e->start();
        ai::BasicAi bot;
        QHash<QString, int> counts;
        connect(e.get(), &GameEngine::eventOccurred, this,
                [&](const QJsonObject &ev) { ++counts[ev.value(QStringLiteral("type")).toString()]; });
        int commands = 0;
        for (; commands < 4000 && e->state().phase != Phase::GameOver; ++commands) {
            const GameState &s = e->state();
            const PlayerId id = s.phase == Phase::AwaitBids ? s.auctionBidders.constFirst() : s.currentPlayerId();
            const auto c = bot.decide(s, e->board(), id);
            QVERIFY(c.has_value());
            const auto r = e->apply(*c);
            QVERIFY2(r.ok, qPrintable(r.error));
        }
        QVERIFY(counts.value(QStringLiteral("propertyBought")) + counts.value(QStringLiteral("stockBought")) > 0);
    }
};

QTEST_GUILESS_MAIN(TestEngine)
#include "tst_engine.moc"
