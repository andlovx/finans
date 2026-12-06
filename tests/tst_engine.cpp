#include "ai/basicai.h"
#include "core/engine.h"

#include <QSignalSpy>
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

    void buyAndPayRent()
    {
        // 1 -> 8 (Rådhusgatan, 2000 kr) for both players.
        auto e = makeEngine({{3, 4}, {3, 4}});
        e->start();
        QVERIFY(e->apply(cmd(CommandType::RollDice, 0)).ok);
        QCOMPARE(e->state().players[0].position, 8);
        QVERIFY(e->state().phase == Phase::AwaitBuyDecision);
        QVERIFY(e->apply(cmd(CommandType::BuyProperty, 0)).ok);
        QCOMPARE(e->state().ownerOf(8), 0);
        QVERIFY(e->apply(cmd(CommandType::EndTurn, 0)).ok);

        const Money before = e->state().players[1].cash;
        QVERIFY(e->apply(cmd(CommandType::RollDice, 1)).ok);
        const Money rent = 2000 * e->rules().rentPercent / 100;
        QCOMPARE(e->state().players[1].cash, before - rent);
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

    void basicAiPlaysWholeTurns()
    {
        auto e = makeEngine({});
        e->start();
        ai::BasicAi bot;
        for (int i = 0; i < 200 && e->state().phase != Phase::GameOver; ++i) {
            const PlayerId id = e->state().currentPlayerId();
            const auto c = bot.decide(e->state(), e->board(), id);
            QVERIFY(c.has_value());
            const auto r = e->apply(*c);
            QVERIFY2(r.ok, qPrintable(r.error));
        }
    }
};

QTEST_GUILESS_MAIN(TestEngine)
#include "tst_engine.moc"
