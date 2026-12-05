#include "net/framing.h"
#include "net/gameclient.h"
#include "server/gameserver.h"

#include <QSignalSpy>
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
};

QTEST_GUILESS_MAIN(TestNetwork)
#include "tst_network.moc"
