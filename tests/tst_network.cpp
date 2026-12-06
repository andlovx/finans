#include "net/framing.h"
#include "net/gameclient.h"
#include "server/gameserver.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace finans;

class TestNetwork : public QObject
{
    Q_OBJECT

private slots:
    void framingRoundTrip()
    {
        net::FrameDecoder d;
        const QJsonObject msg{{QStringLiteral("type"), QStringLiteral("hello")}, {QStringLiteral("n"), 1}};
        const QByteArray frame = net::encodeFrame(msg);
        d.feed(frame.left(3));
        QJsonObject out;
        QCOMPARE(d.next(&out), net::FrameDecoder::Status::NeedMore);
        d.feed(frame.mid(3));
        QCOMPARE(d.next(&out), net::FrameDecoder::Status::Ok);
        QCOMPARE(out, msg);
    }

    void hotSeatGameOverLocalServer()
    {
        server::GameServer srv;
        srv.setAiThinkDelay(0, 0);
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));

        net::GameClient a;
        net::GameClient b;
        QSignalSpy aWelcome(&a, &net::GameClient::welcomed);
        a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(aWelcome.wait());
        QVERIFY(a.isHost());
        QSignalSpy bWelcome(&b, &net::GameClient::welcomed);
        b.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("b"));
        QVERIFY(bWelcome.wait());
        QVERIFY(!b.isHost());

        QSignalSpy aJoined(&a, &net::GameClient::joined);
        QSignalSpy bJoined(&b, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        b.join(QStringLiteral("Bertil"), QStringLiteral("train_red"));
        QVERIFY(aJoined.count() || aJoined.wait());
        QVERIFY(bJoined.count() || bJoined.wait());

        QSignalSpy state(&a, &net::GameClient::stateReceived);
        QSignalSpy seatsB(&b, &net::GameClient::seatsReceived);
        a.startGame();
        QVERIFY(state.wait());
        QVERIFY(seatsB.count() || seatsB.wait());
        QCOMPARE(a.players(), QList<PlayerId>{0});
        QCOMPARE(b.players(), QList<PlayerId>{1});

        // b may not act for a.
        QSignalSpy bError(&b, &net::GameClient::errorOccurred);
        Command roll;
        roll.type = CommandType::RollDice;
        roll.player = 0;
        b.sendCommand(roll);
        QVERIFY(bError.wait());

        QSignalSpy events(&a, &net::GameClient::eventReceived);
        a.sendCommand(roll);
        QVERIFY(events.wait());
    }

    void logFileRecordsGame()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("game.jsonl"));

        server::GameServer srv;
        srv.setAiThinkDelay(0, 0);
        srv.setSeed(42);
        QVERIFY(srv.setLogFile(path));
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));

        net::GameClient a;
        QSignalSpy welcome(&a, &net::GameClient::welcomed);
        a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(welcome.wait());
        QSignalSpy joined(&a, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        a.join(QStringLiteral("Bertil"), QStringLiteral("train_red"));
        QTRY_COMPARE(joined.count(), 2);

        QSignalSpy events(&a, &net::GameClient::eventReceived);
        a.startGame();
        QVERIFY(events.wait());
        Command roll;
        roll.type = CommandType::RollDice;
        roll.player = 0;
        Command outOfTurn = roll;
        outOfTurn.player = 1;
        QSignalSpy errors(&a, &net::GameClient::errorOccurred);
        a.sendCommand(outOfTurn); // rejected by the engine: not player 1's turn
        QVERIFY(errors.wait());
        const int before = events.count();
        a.sendCommand(roll);
        QTRY_VERIFY(events.count() > before);

        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
        QStringList kinds;
        QJsonObject started;
        QStringList eventTypes;
        QList<QJsonObject> commands;
        QList<QJsonObject> rejected;
        while (!f.atEnd()) {
            const QByteArray line = f.readLine().trimmed();
            QJsonParseError err;
            const QJsonObject rec = QJsonDocument::fromJson(line, &err).object();
            QCOMPARE(err.error, QJsonParseError::NoError);
            QVERIFY(rec.contains(QStringLiteral("time")));
            const QString kind = rec.value(QStringLiteral("kind")).toString();
            kinds.append(kind);
            if (kind == QLatin1StringView("gameStarted"))
                started = rec;
            else if (kind == QLatin1StringView("command"))
                commands.append(rec.value(QStringLiteral("command")).toObject());
            else if (kind == QLatin1StringView("rejected"))
                rejected.append(rec);
            else if (kind == QLatin1StringView("event"))
                eventTypes.append(rec.value(QStringLiteral("event")).toObject().value(QStringLiteral("type")).toString());
        }
        QCOMPARE(kinds.constFirst(), QStringLiteral("server")); // "Listening on ..."
        QCOMPARE(started.value(QStringLiteral("seed")).toInteger(), 42);
        QCOMPARE(started.value(QStringLiteral("players")).toArray().size(), 2);
        QVERIFY(started.value(QStringLiteral("rules")).isObject());
        QVERIFY(kinds.indexOf(QStringLiteral("gameStarted")) < kinds.indexOf(QStringLiteral("event")));
        QVERIFY(eventTypes.contains(QStringLiteral("diceRolled")));

        QCOMPARE(commands.size(), 2);
        QCOMPARE(commands.at(0).value(QStringLiteral("player")).toInt(), 1);
        QCOMPARE(commands.at(1), roll.toJson());
        QCOMPARE(rejected.size(), 1);
        QCOMPARE(rejected.constFirst().value(QStringLiteral("command")).toObject().value(QStringLiteral("player")).toInt(), 1);
        QVERIFY(!rejected.constFirst().value(QStringLiteral("error")).toString().isEmpty());
        // The accepted roll comes before the dice it caused.
        const int rollAt = kinds.lastIndexOf(QStringLiteral("command"));
        QCOMPARE(kinds.at(rollAt + 1), QStringLiteral("event"));
    }
};

QTEST_GUILESS_MAIN(TestNetwork)
#include "tst_network.moc"
