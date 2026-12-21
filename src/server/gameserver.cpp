// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameserver.h"

#include "core/protocol.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QSysInfo>

namespace finans::server {

using namespace finans::protocol;

namespace {

// 128 random bits from the system's generator, in hex.
QString randomHex()
{
    quint32 words[4];
    QRandomGenerator::system()->fillRange(words);
    return QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(words), sizeof words).toHex());
}

QString hashKey(const QString &key)
{
    return QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex());
}

} // namespace

GameServer::GameServer(QObject *parent)
    : QObject(parent)
    , m_rules(Rules::loadDefault())
    , m_seed(QRandomGenerator::global()->generate())
    , m_name(QSysInfo::machineHostName())
    , m_gameId(randomHex())
{
    connect(&m_tcp, &QTcpServer::newConnection, this, &GameServer::onNewConnection);
    connect(this, &GameServer::logMessage, this, [this](const QString &m) {
        writeLog(QStringLiteral("server"), {{QStringLiteral("message"), m}});
    });
}

GameServer::~GameServer()
{
    // Destroy the AI before the engine it observes.
    m_ai.reset();
    m_resume.reset();
    m_engine.reset();
}

bool GameServer::setLogFile(const QString &path, QString *error)
{
    m_logFile.close();
    if (path.isEmpty())
        return true;
    m_logFile.setFileName(path);
    if (!m_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        if (error)
            *error = m_logFile.errorString();
        return false;
    }
    return true;
}

void GameServer::writeLog(const QString &kind, QJsonObject record)
{
    if (!m_logFile.isOpen())
        return;
    record.insert(QStringLiteral("time"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    record.insert(QStringLiteral("kind"), kind);
    m_logFile.write(QJsonDocument(record).toJson(QJsonDocument::Compact));
    m_logFile.write("\n");
    m_logFile.flush();
}

bool GameServer::listen(const QHostAddress &address, quint16 port, QString *error)
{
    if (!m_tcp.listen(address, port)) {
        if (error)
            *error = m_tcp.errorString();
        return false;
    }
    emit logMessage(QStringLiteral("Listening on %1:%2").arg(address.toString()).arg(m_tcp.serverPort()));
    return true;
}

bool GameServer::enableDiscovery(quint16 port)
{
    m_discovery = std::make_unique<net::DiscoveryResponder>([this] { return info(); });
    const bool ok = m_discovery->start(port);
    if (!ok)
        emit logMessage(QStringLiteral("LAN discovery unavailable on UDP port %1").arg(port));
    return ok;
}

QJsonObject GameServer::saveGame() const
{
    if (!m_engine)
        return {};
    QJsonArray seats;
    for (const Seat &s : m_seats) {
        QJsonObject seat{{QStringLiteral("name"), s.name}, {QStringLiteral("marker"), s.marker}, {QStringLiteral("ai"), s.ai}};
        if (s.ai)
            seat.insert(QStringLiteral("level"), ai::toString(s.level));
        if (!s.keyHash.isEmpty())
            seat.insert(QStringLiteral("keyHash"), s.keyHash);
        if (s.abandoned)
            seat.insert(QStringLiteral("abandoned"), true);
        seats.append(seat);
    }
    return {{QStringLiteral("id"), m_gameId}, {QStringLiteral("engine"), m_engine->saveJson()}, {QStringLiteral("seats"), seats}};
}

bool GameServer::loadGame(const QJsonObject &save, QString *error)
{
    if (gameStarted() || !m_seats.isEmpty()) {
        if (error)
            *error = QStringLiteral("The table is already in use");
        return false;
    }
    auto engine = GameEngine::restore(save.value(QStringLiteral("engine")).toObject(), m_seed, error);
    if (!engine)
        return false;
    // The seats follow the players; the computer players keep their levels.
    const QJsonArray saved = save.value(QStringLiteral("seats")).toArray();
    for (const Player &p : engine->state().players) {
        const QJsonObject s = saved.at(p.id).toObject();
        const bool ai = s.value(QStringLiteral("ai")).toBool(p.ai);
        const auto level = ai::levelFromString(s.value(QStringLiteral("level")).toString());
        m_seats.append({p.name, p.marker, ai, -1, level.value_or(ai::DefaultLevel), s.value(QStringLiteral("keyHash")).toString(),
                        ai && s.value(QStringLiteral("abandoned")).toBool()});
    }
    // A save from before game ids keeps the new one.
    if (const QString id = save.value(QStringLiteral("id")).toString(); !id.isEmpty())
        m_gameId = id;
    m_resumeFingerprint = fingerprint(save);
    m_rules = engine->rules();
    m_resume = std::move(engine);
    emit logMessage(QStringLiteral("Saved game loaded with %1 players").arg(m_seats.size()));
    return true;
}

namespace {
const QString SaveFormat = QStringLiteral("finans-save");
}

bool GameServer::isSaveFile(const QJsonObject &doc)
{
    return doc.value(QStringLiteral("format")).toString() == SaveFormat
        && doc.value(QStringLiteral("version")).toInt() == SaveFileVersion;
}

QString GameServer::fingerprint(const QJsonObject &game)
{
    return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(game).toJson(QJsonDocument::Compact),
                                                        QCryptographicHash::Sha256).toHex());
}

QJsonObject GameServer::saveFile(const QString &name) const
{
    const QJsonObject game = saveGame();
    if (game.isEmpty())
        return {};
    broadcast(makeMessage(Fingerprint, {{QStringLiteral("game"), m_gameId}, {QStringLiteral("fingerprint"), fingerprint(game)}}));
    QStringList names;
    for (const Seat &s : m_seats)
        names.append(s.name);
    return {
        {QStringLiteral("format"), SaveFormat},
        {QStringLiteral("version"), SaveFileVersion},
        {QStringLiteral("name"), name.trimmed().isEmpty() ? names.join(QStringLiteral(", ")) : name.trimmed()},
        {QStringLiteral("saved"), QDateTime::currentDateTime().toString(Qt::ISODate)},
        {QStringLiteral("turn"), m_engine->state().turn},
        {QStringLiteral("players"), game.value(QStringLiteral("seats"))},
        {QStringLiteral("game"), game},
    };
}

bool GameServer::loadFile(const QJsonObject &doc, QString *error)
{
    if (!isSaveFile(doc)) {
        if (error)
            *error = QStringLiteral("Not a saved game of this version of Finans");
        return false;
    }
    return loadGame(doc.value(QStringLiteral("game")).toObject(), error);
}

bool GameServer::writeFile(const QString &path, const QJsonObject &doc, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(doc).toJson()) < 0 || !file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

void GameServer::autosave()
{
    if (m_autosave.isEmpty() || !m_engine || m_engine->state().phase == Phase::GameOver
        || m_engine->state().turn == m_autosavedTurn)
        return;
    m_autosavedTurn = m_engine->state().turn;
    QString error;
    if (!writeFile(m_autosave, saveFile(), &error))
        emit logMessage(QStringLiteral("Cannot save the game to %1: %2").arg(m_autosave, error));
}

QJsonObject GameServer::info() const
{
    return {
        {QStringLiteral("name"), m_name},
        {QStringLiteral("port"), m_tcp.serverPort()},
        {QStringLiteral("players"), static_cast<int>(m_seats.size())},
        {QStringLiteral("maxPlayers"), m_rules.maxPlayers},
        {QStringLiteral("started"), gameStarted()},
        {QStringLiteral("version"), Version},
    };
}

void GameServer::onNewConnection()
{
    while (QTcpSocket *socket = m_tcp.nextPendingConnection()) {
        const int id = m_nextClientId++;
        auto *conn = new net::Connection(socket, this);
        ClientInfo info;
        info.id = id;
        info.connection = conn;
        m_clients.insert(id, info);
        connect(conn, &net::Connection::messageReceived, this, [this, id](const QJsonObject &m) { onMessage(id, m); });
        connect(conn, &net::Connection::disconnected, this, [this, id] { onDisconnected(id); });
        emit logMessage(QStringLiteral("Client %1 connected from %2").arg(id).arg(conn->peerDescription()));
    }
}

void GameServer::onDisconnected(int clientId)
{
    auto it = m_clients.find(clientId);
    if (it == m_clients.end())
        return;
    it->connection->deleteLater();
    const bool wasHost = it->host;
    m_clients.erase(it);
    emit logMessage(QStringLiteral("Client %1 disconnected").arg(clientId));

    if (resuming()) {
        // A saved game's seat waits for its player again.
        for (Seat &s : m_seats) {
            if (s.clientId == clientId && !s.ai)
                s.clientId = -1;
        }
    } else if (!gameStarted()) {
        m_seats.removeIf([clientId](const Seat &s) { return s.clientId == clientId && !s.ai; });
    } else {
        // Hand the abandoned players over to the computer so the game can go on.
        for (int i = 0; i < m_seats.size(); ++i) {
            if (m_seats[i].clientId == clientId && !m_seats[i].ai) {
                m_seats[i].ai = true;
                m_seats[i].abandoned = true;
                m_seats[i].clientId = -1;
                m_seats[i].level = ai::DefaultLevel;
                m_ai->control(i, ai::createAi(ai::DefaultLevel, m_seed + static_cast<quint32>(i)));
                m_engine->setSettlesOwnDebts(i, false);
                emit logMessage(QStringLiteral("Player %1 is now computer controlled").arg(i));
            }
        }
    }
    if (wasHost && !m_clients.isEmpty()) {
        ClientInfo &next = m_clients.begin().value();
        next.host = true;
        next.connection->send(makeMessage(Welcome, {{QStringLiteral("clientId"), next.id},
                                                    {QStringLiteral("host"), true},
                                                    {QStringLiteral("serverName"), m_name},
                                                    {QStringLiteral("game"), m_gameId}}));
    }
    broadcastLobby();
}

void GameServer::onMessage(int clientId, const QJsonObject &msg)
{
    auto it = m_clients.find(clientId);
    if (it == m_clients.end())
        return;
    ClientInfo &c = it.value();
    const QString type = msg.value(QStringLiteral("type")).toString();

    if (type == Hello) {
        handleHello(c, msg);
        return;
    }
    if (!c.welcomed) {
        sendError(c, QStringLiteral("Say hello first"));
        return;
    }
    if (type == Join)
        handleJoin(c, msg, false);
    else if (type == AddAi)
        handleJoin(c, msg, true);
    else if (type == Start)
        handleStart(c);
    else if (type == CommandMsg)
        handleCommand(c, msg);
    else if (type == Chat)
        handleChat(c, msg);
    else if (type == Save)
        handleSave(c, msg);
    else
        sendError(c, QStringLiteral("Unknown message type '%1'").arg(type));
}

// A chat message goes to everyone, or to the players in "to" (and back to the
// sender). It is sent once per connection: a client with several local
// players tells copies apart by the id. Chat is not written to the game log.
void GameServer::handleChat(ClientInfo &c, const QJsonObject &msg)
{
    const QString text = msg.value(QStringLiteral("text")).toString().trimmed().left(MaxChatLength);
    if (text.isEmpty())
        return;
    int from = -1;
    QString fromName = c.name;
    for (int i = 0; i < m_seats.size(); ++i) {
        if (m_seats[i].clientId == c.id && !m_seats[i].ai) {
            from = i;
            fromName = m_seats[i].name;
            break;
        }
    }
    QList<int> to;
    for (const QJsonValue &v : msg.value(QStringLiteral("to")).toArray()) {
        const int seat = v.toInt(-1);
        if (seat < 0 || seat >= m_seats.size()) {
            sendError(c, QStringLiteral("No such player: %1").arg(seat));
            return;
        }
        if (!to.contains(seat))
            to.append(seat);
    }
    QJsonArray toJson;
    for (int seat : std::as_const(to))
        toJson.append(seat);
    const QJsonObject out = makeMessage(Chat, {{QStringLiteral("id"), m_nextChatId++},
                                               {QStringLiteral("from"), from},
                                               {QStringLiteral("fromName"), fromName},
                                               {QStringLiteral("text"), text},
                                               {QStringLiteral("to"), toJson}});
    if (to.isEmpty()) {
        broadcast(out);
        return;
    }
    for (const ClientInfo &o : std::as_const(m_clients)) {
        bool receives = o.id == c.id;
        for (int seat : std::as_const(to))
            receives = receives || m_seats[seat].clientId == o.id;
        if (o.welcomed && receives)
            o.connection->send(out);
    }
}

void GameServer::handleHello(ClientInfo &c, const QJsonObject &msg)
{
    if (msg.value(QStringLiteral("version")).toInt() != Version) {
        sendError(c, QStringLiteral("Protocol version mismatch (server %1)").arg(Version));
        c.connection->close();
        return;
    }
    bool anyHost = false;
    for (const ClientInfo &o : std::as_const(m_clients))
        anyHost = anyHost || o.host;
    c.welcomed = true;
    c.host = !anyHost;
    c.name = msg.value(QStringLiteral("name")).toString();
    c.connection->send(makeMessage(Welcome, {{QStringLiteral("clientId"), c.id},
                                             {QStringLiteral("host"), c.host},
                                             {QStringLiteral("serverName"), m_name},
                                             {QStringLiteral("game"), m_gameId}}));
    c.connection->send(lobbyMessage());
    if (gameStarted())
        c.connection->send(makeMessage(State, {{QStringLiteral("state"), m_engine->state().toJson()}}));
}

QString GameServer::validateSeat(const QString &name, const QString &marker) const
{
    if (gameStarted())
        return QStringLiteral("The game has already started");
    if (m_seats.size() >= m_rules.maxPlayers)
        return QStringLiteral("The table is full");
    if (name.trimmed().isEmpty())
        return QStringLiteral("A name is required");
    for (const Seat &s : m_seats) {
        if (s.marker == marker)
            return QStringLiteral("That marker is already taken");
    }
    return {};
}

void GameServer::handleJoin(ClientInfo &c, const QJsonObject &msg, bool ai)
{
    if (ai && !c.host) {
        sendError(c, QStringLiteral("Only the host can add computer players"));
        return;
    }
    const QString name = msg.value(QStringLiteral("name")).toString().trimmed();
    const QString key = msg.value(QStringLiteral("key")).toString();
    if (resuming()) {
        takeSavedSeat(c, name, key, ai);
        return;
    }
    if (gameStarted() && !ai && takeSeatBack(c, name, key))
        return;
    const QString marker = msg.value(QStringLiteral("marker")).toString();
    const QString err = validateSeat(name, marker);
    if (!err.isEmpty()) {
        sendError(c, err);
        return;
    }
    auto level = ai::DefaultLevel;
    if (ai && msg.contains(QStringLiteral("level"))) {
        const auto chosen = ai::levelFromString(msg.value(QStringLiteral("level")).toString());
        if (!chosen) {
            sendError(c, QStringLiteral("Unknown computer level '%1'").arg(msg.value(QStringLiteral("level")).toString()));
            return;
        }
        level = *chosen;
    }
    m_seats.append({name, marker, ai, -1, level, {}, false});
    if (!ai) // computer seats are announced through the lobby only
        seat(c, static_cast<int>(m_seats.size() - 1), {});
    emit logMessage(QStringLiteral("%1 joined as %2%3").arg(name, marker, ai ? QStringLiteral(" (AI, %1)").arg(ai::toString(level)) : QString()));
    broadcastLobby();
}

// The client gets the seat, with its key: a new one for a seat that had
// none, else the one it showed.
void GameServer::seat(ClientInfo &c, int index, const QString &key)
{
    Seat &s = m_seats[index];
    QString k = key;
    if (s.keyHash.isEmpty() || !keyFits(s, k)) {
        k = randomHex();
        s.keyHash = hashKey(k);
    }
    s.clientId = c.id;
    c.connection->send(makeMessage(Joined, {{QStringLiteral("seat"), index}, {QStringLiteral("name"), s.name}, {QStringLiteral("key"), k}}));
}

bool GameServer::keyFits(const Seat &s, const QString &key) const
{
    return s.keyHash.isEmpty() || hashKey(key) == s.keyHash;
}

void GameServer::sendSeats(ClientInfo &c)
{
    QJsonArray mine;
    for (int i = 0; i < m_seats.size(); ++i) {
        if (m_seats[i].clientId == c.id)
            mine.append(i);
    }
    c.connection->send(makeMessage(Seats, {{QStringLiteral("players"), mine}}));
}

// A person who left takes their seat back from the computer, with its key.
bool GameServer::takeSeatBack(ClientInfo &c, const QString &name, const QString &key)
{
    for (int i = 0; i < m_seats.size(); ++i) {
        Seat &s = m_seats[i];
        if (!s.abandoned || s.name.compare(name, Qt::CaseInsensitive) != 0)
            continue;
        if (s.keyHash.isEmpty() || !keyFits(s, key)) {
            sendError(c, QStringLiteral("Only %1's own computer can take their seat back").arg(s.name));
            return true;
        }
        s.ai = false;
        s.abandoned = false;
        m_ai->release(i);
        m_engine->setSettlesOwnDebts(i, true);
        seat(c, i, key);
        sendSeats(c);
        emit logMessage(QStringLiteral("%1 took their seat back").arg(s.name));
        broadcastLobby();
        m_ai->poke();
        return true;
    }
    return false;
}

void GameServer::takeSavedSeat(ClientInfo &c, const QString &name, const QString &key, bool ai)
{
    if (ai) {
        sendError(c, QStringLiteral("A saved game has all its players"));
        return;
    }
    for (int i = 0; i < m_seats.size(); ++i) {
        Seat &s = m_seats[i];
        const bool open = (!s.ai || (s.abandoned && !s.keyHash.isEmpty())) && s.clientId < 0;
        if (!open || s.name.compare(name, Qt::CaseInsensitive) != 0)
            continue;
        if (m_keysRequired && !keyFits(s, key)) {
            sendError(c, QStringLiteral("Only %1's own computer can take their seat").arg(s.name));
            return;
        }
        s.ai = false;
        s.abandoned = false;
        seat(c, i, key);
        emit logMessage(QStringLiteral("%1 took their seat again").arg(s.name));
        broadcastLobby();
        return;
    }
    QStringList free;
    for (const Seat &s : std::as_const(m_seats)) {
        if ((!s.ai || (s.abandoned && !s.keyHash.isEmpty())) && s.clientId < 0)
            free.append(s.name);
    }
    sendError(c, free.isEmpty() ? QStringLiteral("Every seat of this saved game is taken")
                                : QStringLiteral("This is a saved game: join as one of %1").arg(free.join(QStringLiteral(", "))));
}

void GameServer::handleStart(ClientInfo &c)
{
    if (!c.host) {
        sendError(c, QStringLiteral("Only the host can start the game"));
        return;
    }
    if (gameStarted()) {
        sendError(c, QStringLiteral("The game has already started"));
        return;
    }
    const bool resumed = resuming();
    if (resumed) {
        // A seat of the saved game that nobody took is played by the computer.
        for (Seat &s : m_seats) {
            if (!s.ai && s.clientId < 0) {
                s.ai = true;
                s.abandoned = true; // its player can still take it back
                s.level = ai::DefaultLevel;
                emit logMessage(QStringLiteral("%1 is now computer controlled").arg(s.name));
            }
        }
        m_engine = std::move(m_resume);
        m_resumeFingerprint.clear();
    } else {
        QString error;
        m_engine = GameEngine::createDefault(m_rules, m_seed, &error);
        if (!m_engine) {
            sendError(c, error);
            return;
        }
    }
    m_ai = std::make_unique<ai::AiDirector>(m_engine.get());
    m_ai->setThinkDelay(m_aiDelayMs);
    m_ai->setStepDelay(m_aiStepMs);
    m_ai->setStepping(m_aiStepping);
    connect(m_ai.get(), &ai::AiDirector::stepReady, this, &GameServer::aiStepReady);
    if (!resumed) {
        for (const Seat &s : std::as_const(m_seats))
            m_engine->addPlayer(s.name, s.marker, s.ai);
    }

    QJsonArray players;
    for (const Seat &s : std::as_const(m_seats)) {
        QJsonObject player{{QStringLiteral("name"), s.name}, {QStringLiteral("marker"), s.marker}, {QStringLiteral("ai"), s.ai}};
        if (s.ai)
            player.insert(QStringLiteral("level"), ai::toString(s.level));
        players.append(player);
    }
    if (resumed) {
        writeLog(QStringLiteral("gameResumed"), {{QStringLiteral("seed"), static_cast<qint64>(m_seed)},
                                                 {QStringLiteral("save"), m_engine->saveJson()},
                                                 {QStringLiteral("players"), players}});
    } else {
        writeLog(QStringLiteral("gameStarted"), {{QStringLiteral("seed"), static_cast<qint64>(m_seed)},
                                                 {QStringLiteral("rules"), m_rules.toJson()},
                                                 {QStringLiteral("players"), players}});
    }

    connect(m_engine.get(), &GameEngine::commandReceived, this, [this](const QJsonObject &cmd) {
        writeLog(QStringLiteral("command"), {{QStringLiteral("command"), cmd}});
    });
    connect(m_engine.get(), &GameEngine::commandRejected, this, [this](const QJsonObject &cmd, const QString &error) {
        writeLog(QStringLiteral("rejected"), {{QStringLiteral("command"), cmd}, {QStringLiteral("error"), error}});
    });
    connect(m_engine.get(), &GameEngine::eventOccurred, this, [this](const QJsonObject &ev) {
        writeLog(QStringLiteral("event"), {{QStringLiteral("event"), ev}});
        broadcast(makeMessage(Event, {{QStringLiteral("event"), ev}}));
    });
    connect(m_engine.get(), &GameEngine::stateChanged, this, &GameServer::broadcastState);
    connect(m_engine.get(), &GameEngine::stateChanged, this, &GameServer::autosave);
    // People settle their own debts; the computer pays at once. A saved
    // game's debt of a seat the computer now plays is settled here.
    for (int i = 0; i < m_seats.size(); ++i)
        m_engine->setSettlesOwnDebts(i, !m_seats.at(i).ai);

    // Tell each client which players it controls.
    for (ClientInfo &client : m_clients)
        sendSeats(client);

    broadcastState(); // lets clients know the players before the first events
    const GameEngine::Result r = resumed ? GameEngine::Result{} : m_engine->start();
    if (!r.ok) {
        m_ai.reset();
        m_engine.reset();
        sendError(c, r.error);
        return;
    }
    for (int i = 0; i < m_seats.size(); ++i) {
        if (m_seats[i].ai)
            m_ai->control(i, ai::createAi(m_seats[i].level, m_seed + static_cast<quint32>(i)));
    }
    broadcastLobby();
    autosave();
    emit logMessage(QStringLiteral("Game %1 with %2 players").arg(resumed ? QStringLiteral("resumed") : QStringLiteral("started")).arg(m_seats.size()));
}

void GameServer::stepAi()
{
    if (m_ai)
        m_ai->step();
}

void GameServer::handleCommand(ClientInfo &c, const QJsonObject &msg)
{
    if (!gameStarted()) {
        sendError(c, QStringLiteral("The game has not started"));
        return;
    }
    const std::optional<Command> cmd = Command::fromJson(msg);
    if (!cmd) {
        sendError(c, QStringLiteral("Malformed command"));
        return;
    }
    if (cmd->player < 0 || cmd->player >= m_seats.size() || m_seats[cmd->player].clientId != c.id) {
        writeLog(QStringLiteral("rejected"), {{QStringLiteral("command"), cmd->toJson()},
                                              {QStringLiteral("error"), QStringLiteral("Client %1 does not control that player").arg(c.id)}});
        sendError(c, QStringLiteral("You do not control that player"));
        return;
    }
    const GameEngine::Result r = m_engine->apply(*cmd);
    if (!r.ok)
        sendError(c, r.error);
}

// The host saves the game at their own computer: the reply is the save file.
void GameServer::handleSave(ClientInfo &c, const QJsonObject &msg)
{
    if (!c.host) {
        sendError(c, QStringLiteral("Only the host can save the game"));
        return;
    }
    if (!gameStarted() || m_engine->state().phase == Phase::GameOver) {
        sendError(c, QStringLiteral("There is no game to save"));
        return;
    }
    c.connection->send(makeMessage(Saved, {{QStringLiteral("save"), saveFile(msg.value(QStringLiteral("name")).toString())}}));
    emit logMessage(QStringLiteral("%1 saved the game").arg(c.name));
}

void GameServer::sendError(ClientInfo &c, const QString &message)
{
    c.connection->send(makeMessage(Error, {{QStringLiteral("message"), message}}));
}

void GameServer::broadcast(const QJsonObject &msg) const
{
    for (const ClientInfo &c : std::as_const(m_clients)) {
        if (c.welcomed)
            c.connection->send(msg);
    }
}

QJsonObject GameServer::lobbyMessage() const
{
    QJsonArray seats;
    for (const Seat &s : m_seats) {
        QJsonObject seat{{QStringLiteral("name"), s.name},
                         {QStringLiteral("marker"), s.marker},
                         {QStringLiteral("ai"), s.ai},
                         {QStringLiteral("clientId"), s.clientId},
                         {QStringLiteral("keyed"), !s.keyHash.isEmpty()}};
        if (s.ai)
            seat.insert(QStringLiteral("level"), ai::toString(s.level));
        if (s.abandoned)
            seat.insert(QStringLiteral("abandoned"), true);
        seats.append(seat);
    }
    return makeMessage(Lobby, {{QStringLiteral("seats"), seats},
                               {QStringLiteral("started"), gameStarted()},
                               {QStringLiteral("resumed"), resuming()},
                               {QStringLiteral("game"), m_gameId},
                               {QStringLiteral("fingerprint"), m_resumeFingerprint},
                               {QStringLiteral("serverName"), m_name},
                               {QStringLiteral("maxPlayers"), m_rules.maxPlayers}});
}

void GameServer::broadcastLobby()
{
    broadcast(lobbyMessage());
}

void GameServer::broadcastState()
{
    broadcast(makeMessage(State, {{QStringLiteral("state"), m_engine->state().toJson()}}));
}

} // namespace finans::server
