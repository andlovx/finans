// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/strategies/basicai.h"
#include "core/fairplay.h"
#include "core/protocol.h"
#include "net/framing.h"
#include "net/gameclient.h"
#include "server/gameserver.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace finans;

// A person's computer that plays its player as the basic computer player
// would, settling their debts as suggested.
void playAsComputer(net::GameClient &client, PlayerId id)
{
    static const Board board = Board::loadDefault();
    QObject::connect(&client, &net::GameClient::stateReceived, &client, [&client, id](const QJsonObject &json) {
        const GameState st = GameState::fromJson(json);
        Command cmd;
        if (!st.debts.isEmpty()) {
            if (st.debts.constFirst().player != id)
                return;
            cmd.type = CommandType::SettleDebt;
            cmd.player = id;
        } else if (st.actor() == id) {
            ai::BasicAi bot;
            const std::optional<Command> c = bot.decide(st, board, id);
            if (!c)
                return;
            cmd = *c;
        } else {
            return;
        }
        client.sendCommand(cmd);
    });
}

class TestNetwork : public QObject
{
    Q_OBJECT

private slots:
    // Every test draws the same "random" numbers, whatever ran before it:
    // the same seeds, secrets and contributions, so the same games.
    void init() { fairplay::setTestSeed(1); }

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
        // One after the other: the server takes the two connections in
        // whatever order they are read, and Anna is to be player 0.
        a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        QVERIFY(aJoined.count() || aJoined.wait());
        b.join(QStringLiteral("Bertil"), QStringLiteral("train_red"));
        QVERIFY(bJoined.count() || bJoined.wait());

        QSignalSpy state(&a, &net::GameClient::stateReceived);
        QSignalSpy seatsB(&b, &net::GameClient::seatsReceived);
        a.startGame();
        QVERIFY(state.wait());
        QVERIFY(seatsB.count() || seatsB.wait());
        QCOMPARE(a.players(), QList<PlayerId>{0});
        QCOMPARE(b.players(), QList<PlayerId>{1});

        // The order of play is drawn by lot. The other client may not act
        // for the player who starts.
        const PlayerId starter = state.last().at(0).toJsonObject().value(QStringLiteral("currentPlayer")).toInt(NoPlayer);
        QVERIFY(starter == 0 || starter == 1);
        net::GameClient &own = starter == 0 ? a : b;
        net::GameClient &other = starter == 0 ? b : a;
        QSignalSpy otherError(&other, &net::GameClient::errorOccurred);
        Command roll;
        roll.type = CommandType::RollDice;
        roll.player = starter;
        other.sendCommand(roll);
        QVERIFY(otherError.wait());

        QSignalSpy events(&own, &net::GameClient::eventReceived);
        own.sendCommand(roll);
        QVERIFY(events.wait());
    }

    // A player at the server's own computer takes the host's part over from
    // a host elsewhere, who connected first; not from one at this computer.
    void hostAtTheServersComputer()
    {
        server::GameServer srv;
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        // Here, every client is at this computer: the first counts as elsewhere.
        net::GameClient remote;
        srv.setThisComputerCheck([&remote](int clientId) { return clientId != remote.clientId(); });
        QSignalSpy remoteWelcome(&remote, &net::GameClient::welcomed);
        remote.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("remote"));
        QVERIFY(remoteWelcome.wait());
        QVERIFY(remote.isHost());

        net::GameClient here;
        QSignalSpy hereWelcome(&here, &net::GameClient::welcomed);
        here.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("here"));
        QVERIFY(hereWelcome.wait());
        QVERIFY(here.isHost());
        QTRY_VERIFY(!remote.isHost());

        // Another at this computer: the host stays.
        net::GameClient other;
        QSignalSpy otherWelcome(&other, &net::GameClient::welcomed);
        other.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("other"));
        QVERIFY(otherWelcome.wait());
        QVERIFY(!other.isHost());
        QVERIFY(here.isHost());
    }

    // A player who joins with a piece someone has gets a free one, and can
    // change it in the lobby to one no one has.
    void piecesGoToOnePlayerEach()
    {
        server::GameServer srv;
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient a;
        net::GameClient b;
        for (net::GameClient *c : {&a, &b}) {
            QSignalSpy welcome(c, &net::GameClient::welcomed);
            c->connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("x"));
            QVERIFY(welcome.wait());
        }
        const auto markerOf = [](const QJsonObject &lobby, int seat) {
            return lobby.value(QStringLiteral("seats")).toArray().at(seat).toObject().value(QStringLiteral("marker")).toString();
        };
        QSignalSpy aJoined(&a, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        QVERIFY(aJoined.wait());

        QSignalSpy lobby(&b, &net::GameClient::lobbyReceived);
        QSignalSpy bError(&b, &net::GameClient::errorOccurred);
        QSignalSpy bJoined(&b, &net::GameClient::joined);
        b.join(QStringLiteral("Bertil"), QStringLiteral("car_blue"));
        QVERIFY(bJoined.wait());
        QVERIFY(lobby.count() || lobby.wait());
        QCOMPARE(bError.count(), 0);
        QCOMPARE(markerOf(lobby.last().at(0).toJsonObject(), 0), QStringLiteral("car_blue"));
        QCOMPARE(markerOf(lobby.last().at(0).toJsonObject(), 1), protocol::Markers.at(1));

        // Bertil takes a free piece; not Anna's, nor anything for Anna's seat.
        lobby.clear();
        b.setMarker(1, QStringLiteral("boat_teal"));
        QVERIFY(lobby.wait());
        QCOMPARE(markerOf(lobby.last().at(0).toJsonObject(), 1), QStringLiteral("boat_teal"));
        // The join page greys out the pieces taken, from the discovery answer.
        QCOMPARE(srv.info().value(QStringLiteral("markers")).toArray(),
                 (QJsonArray{QStringLiteral("car_blue"), QStringLiteral("boat_teal")}));
        b.setMarker(1, QStringLiteral("car_blue"));
        QVERIFY(bError.wait());
        b.setMarker(0, QStringLiteral("plane_orange"));
        QVERIFY(bError.wait());
        b.setMarker(1, QStringLiteral("hat"));
        QVERIFY(bError.wait());
        QCOMPARE(bError.count(), 3);

        // The host changes a computer player's piece.
        lobby.clear();
        a.addAi(QStringLiteral("Computer"), QStringLiteral("train_red"));
        QVERIFY(lobby.wait());
        QCOMPARE(markerOf(lobby.last().at(0).toJsonObject(), 2), QStringLiteral("train_red"));
        lobby.clear();
        a.setMarker(2, QStringLiteral("plane_orange"));
        QVERIFY(lobby.wait());
        QCOMPARE(markerOf(lobby.last().at(0).toJsonObject(), 2), QStringLiteral("plane_orange"));
        b.setMarker(2, QStringLiteral("train_red"));
        QVERIFY(bError.wait());

        // Not once the game is on.
        QSignalSpy state(&a, &net::GameClient::stateReceived);
        a.startGame();
        QVERIFY(state.wait());
        b.setMarker(1, QStringLiteral("train_red"));
        QVERIFY(bError.wait());
    }

    void chatReachesItsRecipients()
    {
        server::GameServer srv;
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient clients[3];
        const QStringList names{QStringLiteral("Anna"), QStringLiteral("Bertil"), QStringLiteral("Cecilia")};
        const QStringList markers{QStringLiteral("car_blue"), QStringLiteral("train_red"), QStringLiteral("boat_teal")};
        for (int i = 0; i < 3; ++i) {
            QSignalSpy welcome(&clients[i], &net::GameClient::welcomed);
            clients[i].connectToServer(QStringLiteral("127.0.0.1"), srv.port(), names[i]);
            QVERIFY(welcome.wait());
            QSignalSpy joined(&clients[i], &net::GameClient::joined);
            clients[i].join(names[i], markers[i]);
            QVERIFY(joined.wait());
        }
        QSignalSpy a(&clients[0], &net::GameClient::chatReceived);
        QSignalSpy b(&clients[1], &net::GameClient::chatReceived);
        QSignalSpy c(&clients[2], &net::GameClient::chatReceived);

        // To Bertil only: Bertil gets it, Anna gets her own copy, Cecilia nothing.
        clients[0].sendChat(QStringLiteral("  Psst, Bertil  "), {1});
        QVERIFY(b.wait());
        QTRY_COMPARE(a.count(), 1);
        const QJsonObject msg = b.constFirst().constFirst().toJsonObject();
        QCOMPARE(msg.value(QStringLiteral("text")).toString(), QStringLiteral("Psst, Bertil"));
        QCOMPARE(msg.value(QStringLiteral("from")).toInt(), 0);
        QCOMPARE(msg.value(QStringLiteral("fromName")).toString(), QStringLiteral("Anna"));
        QCOMPARE(msg.value(QStringLiteral("to")).toArray(), QJsonArray{1});

        // To everyone.
        clients[2].sendChat(QStringLiteral("Hello all"));
        QVERIFY(c.wait());
        QTRY_COMPARE(a.count(), 2);
        QTRY_COMPARE(b.count(), 2);
        QCOMPARE(c.count(), 1);
        QVERIFY(a.last().constFirst().toJsonObject().value(QStringLiteral("id")).toInt()
                > msg.value(QStringLiteral("id")).toInt());

        // An unknown recipient is refused, and an empty message dropped.
        QSignalSpy error(&clients[1], &net::GameClient::errorOccurred);
        clients[1].sendChat(QStringLiteral("Hi"), {7});
        QVERIFY(error.wait());
        clients[1].sendChat(QStringLiteral("   "));
        clients[1].sendChat(QStringLiteral("Done"), {0});
        QTRY_COMPARE(a.count(), 3);
        QCOMPARE(a.last().constFirst().toJsonObject().value(QStringLiteral("text")).toString(), QStringLiteral("Done"));
        QCOMPARE(c.count(), 1);
    }

    void savedGameTakesItsPlayersBack()
    {
        // Anna and Bertil play with a hard computer player, then save.
        QJsonObject save;
        QString annaKey, bertilKey;
        {
            server::GameServer srv;
            srv.setAiThinkDelay(0, 0);
            QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
            net::GameClient a;
            QSignalSpy welcome(&a, &net::GameClient::welcomed);
            a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
            QVERIFY(welcome.wait());
            QSignalSpy joined(&a, &net::GameClient::joined);
            a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
            a.join(QStringLiteral("Bertil"), QStringLiteral("train_red"));
            a.addAi(QStringLiteral("Datorn"), QStringLiteral("boat_teal"), QStringLiteral("hard"));
            QTRY_COMPARE(joined.count(), 2);
            annaKey = joined.at(0).at(2).toString();
            bertilKey = joined.at(1).at(2).toString();
            QVERIFY(srv.saveGame().isEmpty()); // nothing to save before the game
            QSignalSpy state(&a, &net::GameClient::stateReceived);
            a.startGame();
            QVERIFY(state.wait());
            save = srv.saveGame();
        }
        QVERIFY(!save.isEmpty());
        // The keys are the players' own: the save has their hashes only.
        QVERIFY(!annaKey.isEmpty() && annaKey != bertilKey);
        const QByteArray text = QJsonDocument(save).toJson();
        QVERIFY(!text.contains(annaKey.toLatin1()) && !text.contains(bertilKey.toLatin1()));

        server::GameServer srv;
        srv.setAiThinkDelay(100000, 0); // the computer waits: the state stays as saved
        QString error;
        QVERIFY2(srv.loadGame(QJsonDocument::fromJson(QJsonDocument(save).toJson()).object(), &error), qPrintable(error));
        QVERIFY(srv.resuming());
        QVERIFY(!srv.gameStarted());
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));

        net::GameClient host;
        net::GameClient bertil;
        QSignalSpy welcome(&host, &net::GameClient::welcomed);
        QSignalSpy lobby(&host, &net::GameClient::lobbyReceived);
        host.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("host"));
        QVERIFY(welcome.wait());
        QTRY_VERIFY(!lobby.isEmpty());
        QVERIFY(lobby.last().constFirst().toJsonObject().value(QStringLiteral("resumed")).toBool());
        QCOMPARE(lobby.last().constFirst().toJsonObject().value(QStringLiteral("seats")).toArray().size(), 3);

        // Only the saved game's players, by name; no new ones, no computers.
        QSignalSpy hostError(&host, &net::GameClient::errorOccurred);
        host.join(QStringLiteral("Cecilia"), QStringLiteral("plane_white"));
        QVERIFY(hostError.wait());
        QVERIFY(hostError.last().constFirst().toString().contains(QStringLiteral("Anna, Bertil")));
        host.addAi(QStringLiteral("More"), QStringLiteral("plane_white"));
        QVERIFY(hostError.wait());

        // Each seat with its own key only.
        host.join(QStringLiteral("anna"), QString());
        QVERIFY(hostError.wait());
        QVERIFY(hostError.last().constFirst().toString().contains(QStringLiteral("own computer")));
        host.join(QStringLiteral("anna"), QString(), bertilKey);
        QVERIFY(hostError.wait());
        QSignalSpy hostJoined(&host, &net::GameClient::joined);
        host.join(QStringLiteral("anna"), QString(), annaKey);
        QVERIFY(hostJoined.wait());
        QCOMPARE(hostJoined.last().at(0).toInt(), 0);
        QCOMPARE(hostJoined.last().at(2).toString(), annaKey);
        QSignalSpy bWelcome(&bertil, &net::GameClient::welcomed);
        bertil.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("b"));
        QVERIFY(bWelcome.wait());
        QSignalSpy bJoined(&bertil, &net::GameClient::joined);
        bertil.join(QStringLiteral("Bertil"), QString(), bertilKey);
        QVERIFY(bJoined.wait());
        QCOMPARE(bJoined.last().constFirst().toInt(), 1);

        QSignalSpy state(&host, &net::GameClient::stateReceived);
        QSignalSpy seatsB(&bertil, &net::GameClient::seatsReceived);
        host.startGame();
        QVERIFY(state.wait());
        QVERIFY(seatsB.count() || seatsB.wait());
        QCOMPARE(host.players(), QList<PlayerId>{0});
        QCOMPARE(bertil.players(), QList<PlayerId>{1});
        QVERIFY(srv.gameStarted());
        QVERIFY(!srv.resuming());
        // Where it was saved.
        QCOMPARE(srv.engine()->saveJson().value(QStringLiteral("state")),
                 save.value(QStringLiteral("engine")).toObject().value(QStringLiteral("state")));
        QCOMPARE(srv.saveGame().value(QStringLiteral("seats")).toArray().at(2).toObject().value(QStringLiteral("level")).toString(),
                 QStringLiteral("hard"));
    }

    void hostSavesAtTheirComputer()
    {
        server::GameServer srv;
        srv.setAiThinkDelay(100000, 0);
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient host;
        net::GameClient guest;
        QSignalSpy welcome(&host, &net::GameClient::welcomed);
        host.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("host"));
        QVERIFY(welcome.wait());
        QSignalSpy gWelcome(&guest, &net::GameClient::welcomed);
        guest.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("guest"));
        QVERIFY(gWelcome.wait());
        QSignalSpy joined(&host, &net::GameClient::joined);
        QSignalSpy gJoined(&guest, &net::GameClient::joined);
        host.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        guest.join(QStringLiteral("Bertil"), QStringLiteral("train_red"));
        QTRY_COMPARE(joined.count(), 1);
        QTRY_COMPARE(gJoined.count(), 1);

        // Nothing to save before the game starts.
        QSignalSpy hostError(&host, &net::GameClient::errorOccurred);
        QSignalSpy saved(&host, &net::GameClient::saved);
        host.requestSave(QStringLiteral("Early"));
        QVERIFY(hostError.wait());
        QVERIFY(saved.isEmpty());

        QSignalSpy state(&host, &net::GameClient::stateReceived);
        host.startGame();
        QVERIFY(state.wait());

        // Only the host may save.
        QSignalSpy guestError(&guest, &net::GameClient::errorOccurred);
        QSignalSpy guestSaved(&guest, &net::GameClient::saved);
        guest.requestSave(QString());
        QVERIFY(guestError.wait());
        QVERIFY(guestSaved.isEmpty());

        host.requestSave(QStringLiteral("Friday"));
        QVERIFY(saved.wait());
        const QJsonObject file = saved.last().constFirst().toJsonObject();
        QVERIFY(server::GameServer::isSaveFile(file));
        QCOMPARE(file.value(QStringLiteral("name")).toString(), QStringLiteral("Friday"));
        QCOMPARE(file.value(QStringLiteral("players")).toArray().size(), 2);

        // It goes on where it was saved, on another server.
        server::GameServer other;
        QString error;
        QVERIFY2(other.loadFile(file, &error), qPrintable(error));
        QVERIFY(other.resuming());
    }

    void aPlayerWhoLeftTakesTheirSeatBack()
    {
        server::GameServer srv;
        srv.setAiThinkDelay(100000, 0); // the computer waits while Bertil is away
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient a;
        auto b = std::make_unique<net::GameClient>();
        QSignalSpy aWelcome(&a, &net::GameClient::welcomed);
        a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(aWelcome.wait());
        QSignalSpy aJoined(&a, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        QVERIFY(aJoined.wait());
        QSignalSpy bWelcome(b.get(), &net::GameClient::welcomed);
        b->connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("b"));
        QVERIFY(bWelcome.wait());
        QSignalSpy bJoined(b.get(), &net::GameClient::joined);
        b->join(QStringLiteral("Bertil"), QStringLiteral("train_red"));
        QVERIFY(bJoined.wait());
        const QString bertilKey = bJoined.last().at(2).toString();
        QSignalSpy state(&a, &net::GameClient::stateReceived);
        a.startGame();
        QVERIFY(state.wait());

        // Bertil leaves: the computer plays for him.
        QSignalSpy lobby(&a, &net::GameClient::lobbyReceived);
        b.reset();
        QTRY_VERIFY(!lobby.isEmpty() && lobby.last().constFirst().toJsonObject().value(QStringLiteral("seats")).toArray()
                                            .at(1).toObject().value(QStringLiteral("abandoned")).toBool());

        net::GameClient c;
        QSignalSpy cWelcome(&c, &net::GameClient::welcomed);
        c.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("c"));
        QVERIFY(cWelcome.wait());
        QSignalSpy cError(&c, &net::GameClient::errorOccurred);
        QSignalSpy cJoined(&c, &net::GameClient::joined);
        QSignalSpy cSeats(&c, &net::GameClient::seatsReceived);
        // Not without his key, and not a seat whose player is still there.
        c.join(QStringLiteral("Bertil"), QString());
        QVERIFY(cError.wait());
        c.join(QStringLiteral("Anna"), QString(), bertilKey);
        QVERIFY(cError.wait());
        QVERIFY(cJoined.isEmpty());
        // With it he is back.
        c.join(QStringLiteral("bertil"), QString(), bertilKey);
        QVERIFY(cJoined.wait());
        QCOMPARE(cJoined.last().at(0).toInt(), 1);
        QVERIFY(cSeats.count() || cSeats.wait());
        QCOMPARE(c.players(), QList<PlayerId>{1});
        QTRY_VERIFY(!lobby.last().constFirst().toJsonObject().value(QStringLiteral("seats")).toArray().at(1).toObject().value(QStringLiteral("ai")).toBool());
        QCOMPARE(srv.saveGame().value(QStringLiteral("seats")).toArray().at(1).toObject().value(QStringLiteral("ai")).toBool(), false);
    }

    void savesTellTheirFingerprint()
    {
        QJsonObject file;
        QString game;
        {
            server::GameServer srv;
            srv.setAiThinkDelay(100000, 0);
            QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
            net::GameClient host;
            net::GameClient guest;
            for (net::GameClient *c : {&host, &guest}) {
                QSignalSpy welcome(c, &net::GameClient::welcomed);
                c->connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("x"));
                QVERIFY(welcome.wait());
                QSignalSpy joined(c, &net::GameClient::joined);
                c->join(c == &host ? QStringLiteral("Anna") : QStringLiteral("Bertil"),
                        c == &host ? QStringLiteral("car_blue") : QStringLiteral("train_red"));
                QVERIFY(joined.wait());
            }
            game = guest.gameId();
            QVERIFY(!game.isEmpty());
            QCOMPARE(host.gameId(), game);
            QSignalSpy state(&host, &net::GameClient::stateReceived);
            host.startGame();
            QVERIFY(state.wait());

            // Everyone at the table learns what the save is.
            QSignalSpy guestPrint(&guest, &net::GameClient::fingerprintReceived);
            QSignalSpy saved(&host, &net::GameClient::saved);
            host.requestSave(QString());
            QVERIFY(saved.wait());
            QVERIFY(guestPrint.count() || guestPrint.wait());
            file = saved.last().constFirst().toJsonObject();
            QCOMPARE(guestPrint.last().at(0).toString(), game);
            QCOMPARE(guestPrint.last().at(1).toString(), server::GameServer::fingerprint(file.value(QStringLiteral("game")).toObject()));
        }
        const QString print = server::GameServer::fingerprint(file.value(QStringLiteral("game")).toObject());

        // The lobby of the saved game shows it: the same through a file,
        // another one when the save was changed.
        const auto lobbyOf = [](const QJsonObject &doc) {
            server::GameServer srv;
            QString error;
            if (!srv.loadFile(QJsonDocument::fromJson(QJsonDocument(doc).toJson()).object(), &error) || !srv.listen(QHostAddress::LocalHost, 0))
                return QJsonObject();
            net::GameClient c;
            QSignalSpy lobby(&c, &net::GameClient::lobbyReceived);
            c.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("c"));
            lobby.wait();
            return lobby.isEmpty() ? QJsonObject() : lobby.last().constFirst().toJsonObject();
        };
        const QJsonObject same = lobbyOf(file);
        QCOMPARE(same.value(QStringLiteral("game")).toString(), game);
        QCOMPARE(same.value(QStringLiteral("fingerprint")).toString(), print);

        QJsonObject changed = file;
        QJsonObject g = changed.value(QStringLiteral("game")).toObject();
        QJsonObject engine = g.value(QStringLiteral("engine")).toObject();
        QJsonObject st = engine.value(QStringLiteral("state")).toObject();
        QJsonArray players = st.value(QStringLiteral("players")).toArray();
        QJsonObject anna = players.at(0).toObject();
        anna.insert(QStringLiteral("cash"), 1000000);
        players.replace(0, anna);
        st.insert(QStringLiteral("players"), players);
        engine.insert(QStringLiteral("state"), st);
        g.insert(QStringLiteral("engine"), engine);
        changed.insert(QStringLiteral("game"), g);
        changed.insert(QStringLiteral("name"), QStringLiteral("Renamed")); // not part of it
        const QJsonObject other = lobbyOf(changed);
        QCOMPARE(other.value(QStringLiteral("game")).toString(), game);
        QVERIFY(!other.value(QStringLiteral("fingerprint")).toString().isEmpty());
        QVERIFY(other.value(QStringLiteral("fingerprint")).toString() != print);
        QJsonObject renamed = file;
        renamed.insert(QStringLiteral("name"), QStringLiteral("Renamed"));
        QCOMPARE(lobbyOf(renamed).value(QStringLiteral("fingerprint")).toString(), print);
    }

    void aServerOnThisComputerNeedsNoKeys()
    {
        QJsonObject save;
        {
            server::GameServer srv;
            srv.setAiThinkDelay(100000, 0);
            QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
            net::GameClient a;
            QSignalSpy welcome(&a, &net::GameClient::welcomed);
            a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
            QVERIFY(welcome.wait());
            QSignalSpy joined(&a, &net::GameClient::joined);
            a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
            a.join(QStringLiteral("Bertil"), QStringLiteral("train_red"));
            QTRY_COMPARE(joined.count(), 2);
            QSignalSpy state(&a, &net::GameClient::stateReceived);
            a.startGame();
            QVERIFY(state.wait());
            save = srv.saveGame();
        }
        server::GameServer srv;
        srv.setSeatKeysRequired(false);
        QVERIFY(srv.loadGame(save));
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient a;
        QSignalSpy welcome(&a, &net::GameClient::welcomed);
        a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(welcome.wait());
        QSignalSpy joined(&a, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QString());
        QVERIFY(joined.wait());
        QCOMPARE(joined.last().at(0).toInt(), 0);
    }

    void aWholeGameChecksOutAsFair()
    {
        // Anna, at her own computer, against the computer; Cecilia watches.
        server::GameServer srv;
        srv.setAiThinkDelay(0, 0);
        QVERIFY(srv.fairDice());
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient a;
        net::GameClient watcher;
        QSignalSpy aWelcome(&a, &net::GameClient::welcomed);
        a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(aWelcome.wait());
        QSignalSpy wWelcome(&watcher, &net::GameClient::welcomed);
        watcher.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("Cecilia"));
        QVERIFY(wWelcome.wait());
        QSignalSpy joined(&a, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        QVERIFY(joined.wait());
        a.addAi(QStringLiteral("Bertil"), QStringLiteral("train_red"));

        // Anna plays as the basic computer player would, from her computer.
        playAsComputer(a, 0);
        QSignalSpy aAudit(&a, &net::GameClient::auditReceived);
        QSignalSpy wAudit(&watcher, &net::GameClient::auditReceived);
        a.startGame();
        QTRY_VERIFY_WITH_TIMEOUT(aAudit.count() == 1 && wAudit.count() == 1, 120000);
        QVERIFY(srv.engine()->state().phase == Phase::GameOver);

        // Anna's contribution went into the dice, and the game checks out:
        // for her and for the spectator.
        const fairplay::Record record = a.fairRecord();
        QVERIFY(record.recording);
        QCOMPARE(record.contribution.size(), 32);
        const QJsonObject audit = aAudit.last().constFirst().toJsonObject();
        QCOMPARE(audit.value(QStringLiteral("contributions")).toArray().size(), 1);
        QVERIFY(!record.events.isEmpty());
        QCOMPARE(fairplay::verify(audit, record).verdict, fairplay::Verdict::Fair);
        QVERIFY(watcher.fairRecord().contribution.isEmpty());
        QCOMPARE(fairplay::verify(wAudit.last().constFirst().toJsonObject(), watcher.fairRecord()).verdict, fairplay::Verdict::Fair);

        // What a check finds when something was changed.
        QJsonObject wrong = audit;
        wrong.insert(QStringLiteral("secret"), QString::fromLatin1(fairplay::randomBytes().toHex()));
        QCOMPARE(fairplay::verify(wrong, record).verdict, fairplay::Verdict::WrongSecret);
        wrong = audit;
        wrong.insert(QStringLiteral("contributions"), QJsonArray{QString::fromLatin1(fairplay::randomBytes().toHex())});
        QCOMPARE(fairplay::verify(wrong, record).verdict, fairplay::Verdict::ContributionMissing);
        // Other dice than the seeds give: one throw shown differently.
        fairplay::Record shown = record;
        qsizetype throwAt = -1;
        for (qsizetype i = 0; i < shown.events.size() && throwAt < 0; ++i) {
            if (shown.events.at(i).value(QStringLiteral("type")).toString() == QLatin1StringView("diceRolled"))
                throwAt = i;
        }
        QVERIFY(throwAt >= 0);
        QJsonObject rolled = shown.events.at(throwAt);
        QJsonArray dice = rolled.value(QStringLiteral("dice")).toArray();
        dice.replace(0, dice.at(0).toInt() % 6 + 1);
        rolled.insert(QStringLiteral("dice"), dice);
        shown.events.replace(throwAt, rolled);
        const fairplay::Check check = fairplay::verify(audit, shown);
        QCOMPARE(check.verdict, fairplay::Verdict::EventsDiffer);
        QCOMPARE(check.event, int(throwAt));
        QCOMPARE(check.type, QStringLiteral("diceRolled"));
        QCOMPARE(check.seen, rolled);
        QCOMPARE(check.replayed, record.events.at(throwAt));
        // Written down: what differs, the audit and what was seen.
        const QJsonObject report = fairplay::report(check, audit, shown);
        QCOMPARE(report.value(QStringLiteral("verdict")).toString(), QStringLiteral("eventsDiffer"));
        QCOMPARE(report.value(QStringLiteral("event")).toInt(), int(throwAt));
        QCOMPARE(report.value(QStringLiteral("seen")).toObject(), rolled);
        QCOMPARE(report.value(QStringLiteral("audit")).toObject(), audit);
        QCOMPARE(report.value(QStringLiteral("record")).toObject().value(QStringLiteral("events")).toArray().size(),
                 shown.events.size());
        // A command left out.
        wrong = audit;
        QJsonArray steps = wrong.value(QStringLiteral("steps")).toArray();
        steps.removeAt(steps.size() / 2);
        wrong.insert(QStringLiteral("steps"), steps);
        QVERIFY(fairplay::verify(wrong, record).verdict != fairplay::Verdict::Fair);
    }

    void aResumedGameChecksOutAsFair()
    {
        // Anna saves a game a few throws in.
        QJsonObject file;
        QString key;
        {
            server::GameServer srv;
            srv.setAiThinkDelay(100000, 0);
            QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
            net::GameClient a;
            QSignalSpy welcome(&a, &net::GameClient::welcomed);
            a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
            QVERIFY(welcome.wait());
            QSignalSpy joined(&a, &net::GameClient::joined);
            a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
            QVERIFY(joined.wait());
            key = joined.last().at(2).toString();
            a.addAi(QStringLiteral("Bertil"), QStringLiteral("train_red"));
            QSignalSpy state(&a, &net::GameClient::stateReceived);
            a.startGame();
            QVERIFY(state.wait());
            file = srv.saveFile();
        }

        // She goes on with it another day, to the end.
        server::GameServer srv;
        srv.setAiThinkDelay(0, 0);
        QString error;
        QVERIFY2(srv.loadFile(QJsonDocument::fromJson(QJsonDocument(file).toJson()).object(), &error), qPrintable(error));
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient a;
        QSignalSpy welcome(&a, &net::GameClient::welcomed);
        a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(welcome.wait());
        QSignalSpy joined(&a, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QString(), key);
        QVERIFY(joined.wait());
        playAsComputer(a, 0);
        QSignalSpy audit(&a, &net::GameClient::auditReceived);
        a.startGame();
        QTRY_VERIFY_WITH_TIMEOUT(audit.count() == 1, 120000);
        const fairplay::Record record = a.fairRecord();
        QCOMPARE(record.fingerprint, server::GameServer::fingerprint(file.value(QStringLiteral("game")).toObject()));
        const QJsonObject report = audit.last().constFirst().toJsonObject();
        QCOMPARE(fairplay::verify(report, record).verdict, fairplay::Verdict::Fair);
        // Not from the save the lobby showed.
        fairplay::Record other = record;
        other.fingerprint = fairplay::hash("another save");
        QCOMPARE(fairplay::verify(report, other).verdict, fairplay::Verdict::OtherSave);
    }

    void aGameAPlayerLeftChecksOutAsFair()
    {
        // Anna leaves early; the computer plays her (and settles her debts)
        // from then on. Cecilia, watching, checks the game.
        server::GameServer srv;
        srv.setAiThinkDelay(0, 0);
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        auto a = std::make_unique<net::GameClient>();
        net::GameClient watcher;
        QSignalSpy aWelcome(a.get(), &net::GameClient::welcomed);
        a->connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(aWelcome.wait());
        QSignalSpy wWelcome(&watcher, &net::GameClient::welcomed);
        watcher.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("Cecilia"));
        QVERIFY(wWelcome.wait());
        QSignalSpy joined(a.get(), &net::GameClient::joined);
        a->join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        QVERIFY(joined.wait());
        a->addAi(QStringLiteral("Bertil"), QStringLiteral("train_red"));
        QSignalSpy audit(&watcher, &net::GameClient::auditReceived);
        QSignalSpy state(&watcher, &net::GameClient::stateReceived);
        a->startGame();
        QVERIFY(state.wait());
        a.reset();
        QTRY_VERIFY_WITH_TIMEOUT(audit.count() == 1, 120000);
        const QJsonObject report = audit.last().constFirst().toJsonObject();
        bool handedOver = false;
        for (const QJsonValue &step : report.value(QStringLiteral("steps")).toArray())
            handedOver = handedOver || step.toObject().contains(QStringLiteral("settles"));
        QVERIFY(handedOver);
        QCOMPARE(report.value(QStringLiteral("contributions")).toArray().size(), 1);
        QCOMPARE(fairplay::verify(report, watcher.fairRecord()).verdict, fairplay::Verdict::Fair);
    }

    void aLongAuditComesInParts()
    {
        // Messages of at most 1.5 KiB, not much more than an audit without
        // its steps (about 800 bytes): any game's audit is split.
        constexpr qsizetype Limit = 1536;
        server::GameServer srv;
        srv.setAiThinkDelay(0, 0);
        srv.setMaxAuditMessage(Limit);
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));

        // A spectator that reads the frames as they come (after Anna, who
        // is the host).
        net::FrameDecoder decoder;
        qsizetype parts = 0, largest = 0;
        QTcpSocket raw;
        connect(&raw, &QTcpSocket::readyRead, this, [&] {
            decoder.feed(raw.readAll());
            QJsonObject msg;
            while (decoder.next(&msg) == net::FrameDecoder::Status::Ok) {
                const QString type = msg.value(QStringLiteral("type")).toString();
                if (type == protocol::Audit || type == protocol::AuditSteps) {
                    largest = qMax(largest, QJsonDocument(msg).toJson(QJsonDocument::Compact).size());
                    parts += type == protocol::AuditSteps ? 1 : 0;
                }
            }
        });
        net::GameClient a;
        QSignalSpy welcome(&a, &net::GameClient::welcomed);
        a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(welcome.wait());
        QSignalSpy joined(&a, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        QVERIFY(joined.wait());
        a.addAi(QStringLiteral("Bertil"), QStringLiteral("train_red"));
        raw.connectToHost(QHostAddress::LocalHost, srv.port());
        QVERIFY(raw.waitForConnected());
        raw.write(net::encodeFrame(protocol::makeMessage(protocol::Hello, {{QStringLiteral("version"), protocol::Version},
                                                                            {QStringLiteral("name"), QStringLiteral("raw")}})));
        QTRY_COMPARE(srv.info().value(QStringLiteral("players")).toInt(), 2);
        playAsComputer(a, 0);
        QSignalSpy audit(&a, &net::GameClient::auditReceived);
        a.startGame();
        QTRY_VERIFY_WITH_TIMEOUT(audit.count() == 1, 120000);
        QTRY_VERIFY(largest > 0);

        // In parts of at most the limit, put together again: the whole game.
        const QJsonObject report = audit.last().constFirst().toJsonObject();
        QVERIFY(QJsonDocument(report).toJson(QJsonDocument::Compact).size() > 4 * Limit);
        QVERIFY(parts >= 3);
        QVERIFY2(largest <= Limit, qPrintable(QString::number(largest)));
        QCOMPARE(fairplay::verify(report, a.fairRecord()).verdict, fairplay::Verdict::Fair);
    }

    void aFixedSeedIsNotFairPlay()
    {
        server::GameServer srv;
        srv.setSeed(42);
        QVERIFY(!srv.fairDice());
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient a;
        QSignalSpy welcome(&a, &net::GameClient::welcomed);
        QSignalSpy lobby(&a, &net::GameClient::lobbyReceived);
        a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
        QVERIFY(welcome.wait());
        QTRY_VERIFY(!lobby.isEmpty());
        QVERIFY(lobby.last().constFirst().toJsonObject().value(QStringLiteral("seedCommit")).toString().isEmpty());
        QSignalSpy joined(&a, &net::GameClient::joined);
        a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
        QVERIFY(joined.wait());
        a.addAi(QStringLiteral("Bertil"), QStringLiteral("train_red"));
        QSignalSpy state(&a, &net::GameClient::stateReceived);
        a.startGame();
        QVERIFY(state.wait());
        QVERIFY(!a.fairRecord().recording);
    }

    void aSavedDebtWaitsForItsPlayer()
    {
        // Anna, at the table with a computer player, is 7 000 kr short and
        // the game is saved.
        QJsonObject save;
        QString annaKey;
        {
            server::GameServer srv;
            srv.setAiThinkDelay(100000, 0);
            QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
            net::GameClient a;
            QSignalSpy welcome(&a, &net::GameClient::welcomed);
            a.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("a"));
            QVERIFY(welcome.wait());
            QSignalSpy joined(&a, &net::GameClient::joined);
            a.join(QStringLiteral("Anna"), QStringLiteral("car_blue"));
            a.addAi(QStringLiteral("Bertil"), QStringLiteral("train_red"));
            QTRY_COMPARE(joined.count(), 1);
            annaKey = joined.at(0).at(2).toString();
            QSignalSpy state(&a, &net::GameClient::stateReceived);
            a.startGame();
            QVERIFY(state.wait());
            auto *e = const_cast<GameEngine *>(srv.engine());
            GameState &s = e->stateForTesting();
            s.owners.insert(14, 0);
            s.owners.insert(15, 0);
            s.players[0].cash = -7000;
            Debt d;
            d.player = 0;
            d.reason = QStringLiteral("rent");
            d.to = 1;
            s.debts.append(d);
            e->refreshOffers();
            save = srv.saveFile();
        }
        const auto resume = [&save, &annaKey](bool annaComes) {
            auto srv = std::make_unique<server::GameServer>();
            srv->setAiThinkDelay(100000, 0);
            QString error;
            if (!srv->loadFile(save, &error) || !srv->listen(QHostAddress::LocalHost, 0))
                return srv;
            net::GameClient host;
            QSignalSpy welcome(&host, &net::GameClient::welcomed);
            host.connectToServer(QStringLiteral("127.0.0.1"), srv->port(), QStringLiteral("host"));
            welcome.wait();
            if (annaComes) {
                QSignalSpy joined(&host, &net::GameClient::joined);
                host.join(QStringLiteral("Anna"), QString(), annaKey);
                joined.wait();
            }
            QSignalSpy state(&host, &net::GameClient::stateReceived);
            host.startGame();
            state.wait();
            return srv;
        };
        // Back at the table, Anna settles it herself: the game waits.
        {
            auto srv = resume(true);
            QVERIFY(srv->gameStarted());
            QCOMPARE(srv->engine()->state().debts.size(), 1);
            QCOMPARE(srv->engine()->state().debts.first().plan.size(), 2);
        }
        // Without her the computer plays Anna, and takes the loans at once.
        {
            auto srv = resume(false);
            QVERIFY(srv->gameStarted());
            QVERIFY(srv->engine()->state().debts.isEmpty());
            QCOMPARE(srv->engine()->state().players[0].cash, Money(1000));
        }
    }

    void serverSavesEveryTurn()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("game.json"));
        const auto readSave = [&path] {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
        };
        {
            server::GameServer srv;
            srv.setAiThinkDelay(0, 0);
            srv.setAutosave(path);
            QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
            net::GameClient host;
            QSignalSpy welcome(&host, &net::GameClient::welcomed);
            host.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("host"));
            QVERIFY(welcome.wait());
            host.addAi(QStringLiteral("Anna"), QStringLiteral("car_blue"));
            host.addAi(QStringLiteral("Bertil"), QStringLiteral("train_red"), QStringLiteral("easy"));
            QSignalSpy state(&host, &net::GameClient::stateReceived);
            host.startGame();
            QVERIFY(state.wait());
            QVERIFY(QFile::exists(path)); // from the start
            // The computer players play on; the file follows the turns.
            QTRY_VERIFY_WITH_TIMEOUT(readSave().value(QStringLiteral("turn")).toInt() >= 3, 20000);
        }
        const QJsonObject doc = readSave();
        QVERIFY(server::GameServer::isSaveFile(doc));
        QCOMPARE(doc.value(QStringLiteral("name")).toString(), QStringLiteral("Anna, Bertil"));
        QCOMPARE(doc.value(QStringLiteral("players")).toArray().size(), 2);

        server::GameServer srv;
        QString error;
        QVERIFY2(srv.loadFile(doc, &error), qPrintable(error));
        QVERIFY(srv.resuming());
        QCOMPARE(doc.value(QStringLiteral("players")).toArray().at(1).toObject().value(QStringLiteral("level")).toString(),
                 QStringLiteral("easy"));
        server::GameServer other;
        QVERIFY(!other.loadFile(QJsonObject{{QStringLiteral("format"), QStringLiteral("something")}}, &error));
    }

    void computerLevelsReachTheLobby()
    {
        server::GameServer srv;
        QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
        net::GameClient host;
        QSignalSpy welcome(&host, &net::GameClient::welcomed);
        host.connectToServer(QStringLiteral("127.0.0.1"), srv.port(), QStringLiteral("host"));
        QVERIFY(welcome.wait());

        QSignalSpy lobby(&host, &net::GameClient::lobbyReceived);
        host.addAi(QStringLiteral("Easy one"), QStringLiteral("car_blue"), QStringLiteral("easy"));
        host.addAi(QStringLiteral("Plain"), QStringLiteral("train_red"));
        // The welcome's own lobby message may come first.
        const auto seatsNow = [&lobby] {
            return lobby.isEmpty() ? QJsonArray()
                                   : lobby.last().constFirst().toJsonObject().value(QStringLiteral("seats")).toArray();
        };
        QTRY_COMPARE(seatsNow().size(), 2);
        const QJsonArray seats = seatsNow();
        QCOMPARE(seats.at(0).toObject().value(QStringLiteral("level")).toString(), QStringLiteral("easy"));
        QCOMPARE(seats.at(1).toObject().value(QStringLiteral("level")).toString(), QStringLiteral("normal"));

        QSignalSpy error(&host, &net::GameClient::errorOccurred);
        host.addAi(QStringLiteral("Cheat"), QStringLiteral("boat_teal"), QStringLiteral("godlike"));
        QVERIFY(error.wait());
        QVERIFY(error.constFirst().constFirst().toString().contains(QStringLiteral("godlike")));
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
