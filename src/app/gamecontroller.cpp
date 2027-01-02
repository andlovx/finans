// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gamecontroller.h"

#include "ai/levels.h"
#include "core/fairplay.h"
#include "core/money.h"
#include "core/protocol.h"
#include "core/rules.h"

#include <QClipboard>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QHostAddress>
#include <QLocale>
#include <QNetworkInterface>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

using namespace finans;

namespace {

struct MarkerInfo {
    const char *id;
    const char *color;
    const char *labelEn; // translated through tr() in markers()
};

constexpr MarkerInfo kMarkers[] = {
    {"car_blue", "#1c3394", QT_TRANSLATE_NOOP("GameController", "Blue car")},
    {"car_yellow", "#f3c228", QT_TRANSLATE_NOOP("GameController", "Yellow car")},
    {"train_clear", "#b9cbd6", QT_TRANSLATE_NOOP("GameController", "White train")},
    {"train_red", "#c81f3c", QT_TRANSLATE_NOOP("GameController", "Red train")},
    {"boat_teal", "#12957a", QT_TRANSLATE_NOOP("GameController", "Green boat")},
    {"plane_orange", "#e8521f", QT_TRANSLATE_NOOP("GameController", "Orange airplane")},
};

QVariantList toVariantList(const QJsonArray &a)
{
    QVariantList l;
    for (const QJsonValue &v : a)
        l.append(v.toInt());
    return l;
}

} // namespace

GameController::GameController(QObject *parent)
    : QObject(parent)
{
    QString error;
    m_board = Board::loadDefault(&error);
    if (!m_board.isValid())
        qWarning("%s", qPrintable(error));
    m_deeds = Deeds::loadDefault(&error);
    if (m_deeds.deeds.isEmpty())
        qWarning("%s", qPrintable(error));
    m_securities = Securities::loadDefault(&error);
    if (m_securities.stocks.isEmpty())
        qWarning("%s", qPrintable(error));
    m_finanstidningen = Deck::loadDefault(DeckType::Finanstidningen, &error);
    m_borstips = Deck::loadDefault(DeckType::Borstips, &error);
    m_layout = BoardLayout::load(QStringLiteral(":/finans/data/board_layout.json"), m_board.size(), &error);
    if (!m_layout.isValid())
        qWarning("%s", qPrintable(error));

    // The system's language if the game has it, else English.
    m_language = QStringLiteral("en");
    for (const Language &l : languages()) {
        if (QLocale(l.code).language() == QLocale::system().language())
            m_language = l.code;
    }

    connect(&m_browser, &net::DiscoveryBrowser::serverFound, this, [this](const QJsonObject &info) {
        const QVariantMap entry = info.toVariantMap();
        // A game on this computer answers on 127.0.0.1 and on its network
        // addresses: listed once, by the address the others use.
        const auto local = [](const QString &host) {
            const QHostAddress a(host);
            return a.isLoopback() || QNetworkInterface::allAddresses().contains(a);
        };
        const QString host = entry.value(QStringLiteral("host")).toString();
        for (qsizetype i = 0; i < m_discovered.size(); ++i) {
            const QVariantMap e = m_discovered.at(i).toMap();
            if (e.value(QStringLiteral("port")) != entry.value(QStringLiteral("port")))
                continue;
            const QString seen = e.value(QStringLiteral("host")).toString();
            if (seen == host)
                return;
            if (local(seen) && local(host)) {
                if (QHostAddress(seen).isLoopback() && !QHostAddress(host).isLoopback()) {
                    m_discovered.replace(i, entry);
                    emit discoveredServersChanged();
                }
                return;
            }
        }
        m_discovered.append(entry);
        emit discoveredServersChanged();
    });
}

GameController::~GameController()
{
    m_clients.clear();
    m_server.reset();
}

void GameController::attachEngine(QQmlEngine *engine)
{
    m_engine = engine;
    applyLanguage();
}

// ---------------------------------------------------------------- language

void GameController::rememberLanguage()
{
    const QString saved = QSettings().value(QStringLiteral("language")).toString();
    if (isLanguage(saved))
        setLanguage(saved);
    m_rememberLanguage = true;
}

void GameController::setLanguage(const QString &language)
{
    if (language == m_language || !isLanguage(language))
        return;
    m_language = language;
    if (m_rememberLanguage)
        QSettings().setValue(QStringLiteral("language"), language);
    applyLanguage();
    emit languageChanged();
    emit squaresChanged();
    emit stateChanged();
}

void GameController::applyLanguage()
{
    QCoreApplication::removeTranslator(&m_translator);
    // English is the source text: it has no translation file.
    if (m_language != QLatin1StringView("en")
        && m_translator.load(QStringLiteral(":/i18n/finans_%1.qm").arg(m_language))) {
        QCoreApplication::installTranslator(&m_translator);
    }
    if (m_engine)
        m_engine->retranslate();
}

// ---------------------------------------------------------------- connection

bool GameController::connected() const
{
    return primary() && primary()->isConnected();
}

bool GameController::isHost() const
{
    return primary() && primary()->isHost();
}

net::GameClient *GameController::primary() const
{
    return m_clients.empty() ? nullptr : m_clients.front().get();
}

net::GameClient *GameController::clientFor(PlayerId id) const
{
    for (const auto &c : m_clients) {
        if (c->controls(id))
            return c.get();
    }
    return nullptr;
}

void GameController::setStatus(const QString &status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void GameController::setInGame(bool inGame)
{
    if (m_inGame == inGame)
        return;
    m_inGame = inGame;
    emit inGameChanged();
}

void GameController::connectClient(net::GameClient *client, bool isPrimary)
{
    connect(client, &net::GameClient::errorOccurred, this, [this](const QString &e) {
        qInfo("server error: %s", qPrintable(e));
        setStatus(e);
        if (m_savePending) {
            m_savePending = false;
            emit saveFinished(e);
            return;
        }
        emit notify(e);
    });
    // Private messages only reach the connection of the player they are for.
    connect(client, &net::GameClient::chatReceived, this, &GameController::onChat);
    // The seat keys of this computer's players, and what the saves made were.
    connect(client, &net::GameClient::joined, this, [this, client](int, const QString &name, const QString &key) {
        records().keepKey(client->gameId(), name, key);
    });
    connect(client, &net::GameClient::fingerprintReceived, this, [this](const QString &game, const QString &fingerprint) {
        records().keepFingerprint(game, fingerprint);
    });
    if (!isPrimary)
        return;
    // A seat taken back from the computer: the player is ours again.
    connect(client, &net::GameClient::seatsReceived, this, &GameController::stateChanged);
    connect(client, &net::GameClient::welcomed, this, &GameController::connectionChanged);
    connect(client, &net::GameClient::disconnected, this, [this] {
        setStatus(tr("Disconnected from server"));
        if (m_savePending) {
            m_savePending = false;
            emit saveFinished(tr("Disconnected from server"));
        }
        emit connectionChanged();
    });
    connect(client, &net::GameClient::lobbyReceived, this, &GameController::onLobby);
    connect(client, &net::GameClient::auditReceived, this, &GameController::onAudit);
    connect(client, &net::GameClient::saved, this, [this](const QJsonObject &save) {
        m_savePending = false;
        emit saveFinished(storeSave(save));
    });
    // The host can change when the first one leaves.
    connect(client, &net::GameClient::welcomed, this, &GameController::stateChanged);
    connect(client, &net::GameClient::stateReceived, this, [this](const QJsonObject &state) { receive(true, state); });
    connect(client, &net::GameClient::eventReceived, this, [this](const QJsonObject &ev) { receive(false, ev); });
}

void GameController::startLocalGame(const QVariantList &seats, bool lan, int port)
{
    leaveGame();
    if (!openServer(lan, port))
        return;
    for (const QVariant &v : seats) {
        const QVariantMap m = v.toMap();
        Pending p{m.value(QStringLiteral("name")).toString(), m.value(QStringLiteral("marker")).toString(),
                  m.value(QStringLiteral("ai")).toBool(), m.value(QStringLiteral("level")).toString()};
        (p.ai ? m_pendingAi : m_pendingLocal).append(p);
    }
    m_autoStart = !lan;
    connectNextLocal();
}

// The server for a game hosted here: on this computer only, or on the LAN.
bool GameController::openServer(bool lan, int port)
{
    m_lan = lan;
    m_server = std::make_unique<server::GameServer>();
    // Only this computer reaches a server that is not on the LAN.
    m_server->setSeatKeysRequired(lan);
    connect(m_server.get(), &server::GameServer::logMessage, this, [](const QString &m) { qInfo("server: %s", qPrintable(m)); });
    if (QString logError; !m_server->setLogFile(m_logFile, &logError))
        qWarning("Cannot open log file %s: %s", qPrintable(m_logFile), qPrintable(logError));
    if (lan)
        m_server->setServerName(QStringLiteral("Finans @ %1").arg(QSysInfo::machineHostName()));
    QString error;
    const QHostAddress address = lan ? QHostAddress(QHostAddress::Any) : QHostAddress(QHostAddress::LocalHost);
    if (!m_server->listen(address, lan ? static_cast<quint16>(port) : 0, &error)) {
        setStatus(tr("Could not start server: %1").arg(error));
        m_server.reset();
        m_lan = false;
        return false;
    }
    if (lan)
        m_server->enableDiscovery(protocol::DiscoveryPort);
    m_serverPort = m_server->port();
    m_server->setAiStepping(m_stepping);
    connect(m_server.get(), &server::GameServer::aiStepReady, this, [this](const QJsonObject &cmd) {
        m_nextStep = describeCommand(cmd);
        emit nextStepChanged();
    });
    setStatus(tr("Starting local server..."));
    emit connectionChanged();
    return true;
}

// Local players connect one after another so that the first one becomes host.
void GameController::connectNextLocal()
{
    const bool needSpectator = m_clients.empty() && m_pendingLocal.isEmpty();
    if (m_pendingLocal.isEmpty() && !needSpectator) {
        net::GameClient *host = primary();
        for (const Pending &p : std::as_const(m_pendingAi))
            host->addAi(p.name, p.marker, p.level);
        m_pendingAi.clear();
        if (m_autoStart)
            host->startGame();
        else
            setStatus(tr("Waiting for players on port %1").arg(m_serverPort));
        return;
    }

    const Pending next = needSpectator ? Pending{tr("Spectator"), {}, false, {}} : m_pendingLocal.takeFirst();
    auto client = std::make_unique<net::GameClient>();
    net::GameClient *c = client.get();
    const bool isPrimary = m_clients.empty();
    m_clients.push_back(std::move(client));
    connectClient(c, isPrimary);
    connect(c, &net::GameClient::welcomed, this, [this, c, next, needSpectator] {
        if (needSpectator)
            connectNextLocal();
        else
            c->join(next.name, next.marker, records().key(c->gameId(), next.name));
    }, Qt::SingleShotConnection);
    connect(c, &net::GameClient::joined, this, [this] { connectNextLocal(); }, Qt::SingleShotConnection);
    c->connectToServer(QStringLiteral("127.0.0.1"), m_serverPort, next.name);
}

void GameController::joinGame(const QString &host, int port, const QString &name, const QString &marker)
{
    leaveGame();
    auto client = std::make_unique<net::GameClient>();
    net::GameClient *c = client.get();
    m_clients.push_back(std::move(client));
    connectClient(c, true);
    m_wantedMarker = marker;
    connect(c, &net::GameClient::welcomed, this, [this, c, name, marker] {
        c->join(name, marker, records().key(c->gameId(), name));
        setStatus(tr("Connected. Waiting for the host to start the game."));
    }, Qt::SingleShotConnection);
    setStatus(tr("Connecting to %1:%2...").arg(host).arg(port));
    c->connectToServer(host, static_cast<quint16>(port), name);
}

void GameController::addAiPlayer(const QString &name, const QString &marker, const QString &level)
{
    if (primary())
        primary()->addAi(name, marker, level);
}

void GameController::startGame()
{
    if (primary())
        primary()->startGame();
}

void GameController::changeMarker(int seat, const QString &marker)
{
    const QVariantMap s = m_lobbySeats.value(seat).toMap();
    if (!s.value(QStringLiteral("canChange")).toBool())
        return;
    // A person's seat through its own connection, a computer's through the host's.
    const int owner = s.value(QStringLiteral("clientId"), -1).toInt();
    for (const auto &c : m_clients) {
        if (s.value(QStringLiteral("ai")).toBool() ? c->isHost() : c->clientId() == owner) {
            c->setMarker(seat, marker);
            return;
        }
    }
}

void GameController::setStepping(bool on)
{
    if (m_stepping == on)
        return;
    m_stepping = on;
    emit steppingChanged();
}

void GameController::step()
{
    if (!m_server || m_nextStep.isEmpty())
        return;
    m_nextStep.clear();
    emit nextStepChanged();
    m_server->stepAi();
}

void GameController::leaveGame()
{
    m_clients.clear();
    m_server.reset();
    if (!m_nextStep.isEmpty()) {
        m_nextStep.clear();
        emit nextStepChanged();
    }
    m_pendingLocal.clear();
    m_pendingAi.clear();
    m_inbox.clear();
    m_held.clear();
    m_boardBusy = false;
    m_paused = false;
    m_sentBusy = false;
    m_lan = false;
    m_state = {};
    m_eventVehicles.clear();
    m_players.clear();
    m_lobbySeats.clear();
    m_lobbyResumed = false;
    m_wantedMarker.clear();
    m_saveAltered = false;
    if (!m_fairPlay.isEmpty()) {
        m_fairPlay.clear();
        m_fairPlayOk = false;
        m_fairPlayDetails.clear();
        m_fairPlayText.clear();
        emit fairPlayChanged();
    }
    m_savePending = false;
    m_log.clear();
    m_chat.clear();
    m_chatIds.clear();
    emit chatChanged();
    setInGame(false);
    emit lobbyChanged();
    emit playerCountChanged();
    emit stateChanged();
    emit logChanged();
    emit connectionChanged();
}

// ---------------------------------------------------------------- saved games

QString GameController::savesFolder() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/saves");
}

GameRecords GameController::records() const
{
    return GameRecords(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/games.json"));
}

bool GameController::canSave() const
{
    if (m_state.phase == Phase::GameOver)
        return false;
    if (m_server)
        return m_server->gameStarted();
    return m_inGame && isHost();
}

QString GameController::defaultSaveName() const
{
    QStringList names;
    for (const Player &p : m_state.players)
        names.append(p.name);
    return names.join(QStringLiteral(", "));
}

QString GameController::saveGame(const QString &name)
{
    if (!canSave())
        return tr("There is no game to save.");
    if (!m_server) {
        // The host of a game on another server: the save file comes back.
        m_savePending = true;
        primary()->requestSave(name);
        return {};
    }
    const QString error = storeSave(m_server->saveFile(name));
    emit saveFinished(error);
    return error;
}

QString GameController::storeSave(QJsonObject save)
{
    if (!server::GameServer::isSaveFile(save))
        return tr("This is not a saved game of this version of Finans.");
    // Which players were at this computer, so that they sit here again.
    QSet<int> here;
    for (const auto &c : m_clients)
        here.insert(c->clientId());
    QJsonArray players = save.value(QStringLiteral("players")).toArray();
    for (int i = 0; i < players.size(); ++i) {
        QJsonObject seat = players.at(i).toObject();
        const int client = m_lobbySeats.value(i).toMap().value(QStringLiteral("clientId"), -1).toInt();
        seat.insert(QStringLiteral("local"), !seat.value(QStringLiteral("ai")).toBool() && here.contains(client));
        players.replace(i, seat);
    }
    save.insert(QStringLiteral("players"), players);
    // A game on another server had its players elsewhere: continue it on the LAN.
    save.insert(QStringLiteral("lan"), m_lan || !m_server);
    const QDateTime now = QDateTime::currentDateTime();
    if (!QDir().mkpath(savesFolder()))
        return tr("Could not create the folder %1.").arg(QDir::toNativeSeparators(savesFolder()));
    QString path = savesFolder() + now.toString(QStringLiteral("/yyyyMMdd-HHmmss")) + QStringLiteral(".json");
    for (int n = 2; QFile::exists(path); ++n)
        path = savesFolder() + now.toString(QStringLiteral("/yyyyMMdd-HHmmss")) + QStringLiteral("-%1.json").arg(n);
    if (QString error; !server::GameServer::writeFile(path, save, &error))
        return tr("Could not save the game: %1").arg(error);
    refreshSavedGames();
    return {};
}

void GameController::refreshSavedGames()
{
    struct Entry {
        QDateTime saved;
        QVariantMap map;
    };
    QList<Entry> entries;
    const QDir dir(savesFolder());
    for (const QFileInfo &info : dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        QFile f(info.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        if (!server::GameServer::isSaveFile(o))
            continue;
        const QDateTime saved = QDateTime::fromString(o.value(QStringLiteral("saved")).toString(), Qt::ISODate);
        QVariantMap m{
            {QStringLiteral("file"), info.absoluteFilePath()},
            {QStringLiteral("name"), o.value(QStringLiteral("name")).toString()},
            {QStringLiteral("saved"), QLocale().toString(saved, QLocale::ShortFormat)},
            {QStringLiteral("turn"), o.value(QStringLiteral("turn")).toInt() + 1},
            {QStringLiteral("lan"), o.value(QStringLiteral("lan")).toBool()},
            {QStringLiteral("players"), o.value(QStringLiteral("players")).toArray().toVariantList()},
        };
        entries.append({saved, m});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) { return a.saved > b.saved; });
    m_savedGames.clear();
    for (const Entry &e : std::as_const(entries))
        m_savedGames.append(e.map);
    emit savedGamesChanged();
}

void GameController::deleteSavedGame(const QString &file)
{
    // Only a save in the saves folder.
    if (QFileInfo(file).absolutePath() == QDir(savesFolder()).absolutePath())
        QFile::remove(file);
    refreshSavedGames();
}

bool GameController::loadSavedGame(const QString &file, bool lan, int port)
{
    leaveGame();
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        setStatus(tr("Could not open the saved game: %1").arg(f.errorString()));
        return false;
    }
    const QJsonObject save = QJsonDocument::fromJson(f.readAll()).object();
    if (!server::GameServer::isSaveFile(save)) {
        setStatus(tr("This is not a saved game of this version of Finans."));
        return false;
    }
    if (!openServer(lan, port))
        return false;
    QString error;
    if (!m_server->loadFile(save, &error)) {
        m_server.reset();
        m_lan = false;
        setStatus(tr("Could not load the saved game: %1").arg(error));
        emit connectionChanged();
        return false;
    }
    for (const QJsonValue &v : save.value(QStringLiteral("players")).toArray()) {
        const QJsonObject p = v.toObject();
        if (!p.value(QStringLiteral("ai")).toBool() && (!lan || p.value(QStringLiteral("local")).toBool()))
            m_pendingLocal.append({p.value(QStringLiteral("name")).toString(), p.value(QStringLiteral("marker")).toString(), false, {}});
    }
    m_autoStart = !lan;
    connectNextLocal();
    return true;
}

void GameController::takeSeat(const QString &name)
{
    if (!m_server || !m_lobbyResumed)
        return;
    m_pendingLocal.append({name, {}, false, {}});
    if (m_pendingLocal.size() == 1)
        connectNextLocal();
}

void GameController::refreshServers()
{
    m_discovered.clear();
    emit discoveredServersChanged();
    m_browser.probe(protocol::DiscoveryPort);
}

// ---------------------------------------------------------------- actions

void GameController::sendFor(CommandType type, const QJsonObject &args)
{
    sendAs(m_state.currentPlayerId(), type, args);
}

void GameController::sendAs(PlayerId id, CommandType type, const QJsonObject &args)
{
    net::GameClient *c = clientFor(id);
    if (!c)
        return;
    Command cmd;
    cmd.type = type;
    cmd.player = id;
    cmd.args = args;
    c->sendCommand(cmd);
}

void GameController::rollDice() { sendFor(CommandType::RollDice); }
void GameController::buyProperty(int square)
{
    sendFor(CommandType::BuyProperty, square ? QJsonObject{{QStringLiteral("square"), square}} : QJsonObject());
}
void GameController::buyStock(const QString &stock) { sendFor(CommandType::BuyStock, {{QStringLiteral("stock"), stock}}); }
void GameController::build(int square, bool raise)
{
    QJsonObject args{{QStringLiteral("square"), square}};
    if (raise)
        args.insert(QStringLiteral("raise"), true);
    sendFor(CommandType::Build, args);
}
void GameController::buyBond(const QString &bond) { sendFor(CommandType::BuyBond, {{QStringLiteral("bond"), bond}}); }
void GameController::deposit(double amount)
{
    sendFor(CommandType::Deposit, {{QStringLiteral("amount"), static_cast<qint64>(amount)}});
}
void GameController::withdraw(double amount)
{
    sendFor(CommandType::Withdraw, {{QStringLiteral("amount"), static_cast<qint64>(amount)}});
}
// Loans and sales at any time (rule b), for whoever the bank window is for.
void GameController::mortgage(int square) { sendAs(bankPlayer(), CommandType::Mortgage, {{QStringLiteral("square"), square}}); }
void GameController::redeem(int square) { sendFor(CommandType::Redeem, {{QStringLiteral("square"), square}}); }
void GameController::sellPlot(int square) { sendAs(bankPlayer(), CommandType::SellToBank, {{QStringLiteral("square"), square}}); }
void GameController::sellStock(const QString &stock) { sendAs(bankPlayer(), CommandType::SellToBank, {{QStringLiteral("stock"), stock}}); }
void GameController::undoPurchase(const QString &key)
{
    const QString kind = key.section(QLatin1Char(':'), 0, 0);
    const QString id = key.section(QLatin1Char(':'), 1);
    if (kind == QLatin1StringView("plot"))
        sendFor(CommandType::UndoPurchase, {{QStringLiteral("square"), id.toInt()}});
    else if (kind == QLatin1StringView("stock") || kind == QLatin1StringView("bond"))
        sendFor(CommandType::UndoPurchase, {{kind, id}});
}
void GameController::bidForPermit(const QString &permit, int seller, double price)
{
    sendAs(bankPlayer(), CommandType::BidForPermit, {{QStringLiteral("permit"), permit}, {QStringLiteral("seller"), seller},
                                                     {QStringLiteral("price"), static_cast<qint64>(price)}});
}
void GameController::auctionCard(const QString &card) { sendFor(CommandType::AuctionCard, {{QStringLiteral("card"), card}}); }
void GameController::placeBid(int playerId, double amount)
{
    if (personHere(playerId))
        m_myBids.insert(playerId, static_cast<Money>(amount));
    sendAs(playerId, CommandType::PlaceBid, {{QStringLiteral("amount"), static_cast<qint64>(amount)}});
}
void GameController::choose(const QString &option, bool raise)
{
    if (m_state.choices.isEmpty())
        return;
    QJsonObject args{{QStringLiteral("option"), option}};
    if (raise)
        args.insert(QStringLiteral("raise"), true);
    sendAs(m_state.choices.first().player, CommandType::Choose, args);
}
void GameController::declineProperty() { sendFor(CommandType::DeclineProperty); }
void GameController::endTurn() { sendFor(CommandType::EndTurn); }

// Chat goes out as the player whose turn it is when that player sits here
// (several may, in a hot-seat game), else as the first player here.
net::GameClient *GameController::chatClient() const
{
    if (net::GameClient *c = clientFor(m_state.currentPlayerId()))
        return c;
    for (const auto &c : m_clients) {
        if (!c->players().isEmpty())
            return c.get();
    }
    return primary();
}

int GameController::chatSender() const
{
    const net::GameClient *c = chatClient();
    return c && !c->players().isEmpty() ? c->players().constFirst() : NoPlayer;
}

void GameController::setBoardBusy(bool busy)
{
    m_boardBusy = busy;
    // Not from within the board's own change: what the news does to the
    // board (a new step) would not be seen there.
    if (!busy)
        QMetaObject::invokeMethod(this, &GameController::drain, Qt::QueuedConnection);
    sendBusyState();
}

void GameController::setPaused(bool paused)
{
    if (paused == m_paused)
        return;
    m_paused = paused;
    if (!paused)
        QMetaObject::invokeMethod(this, &GameController::drain, Qt::QueuedConnection);
    sendBusyState();
}

// Busy while the board shows something, the server's news waits or the
// game is paused: the computer players wait meanwhile.
void GameController::sendBusyState()
{
    if (m_draining)
        return;
    const bool busy = m_boardBusy || m_paused || !m_inbox.isEmpty();
    if (busy == m_sentBusy)
        return;
    m_sentBusy = busy;
    if (!m_clients.empty() && m_clients.front())
        m_clients.front()->sendBusy(busy);
}

void GameController::receive(bool isState, const QJsonObject &data)
{
    m_inbox.append({isState, false, data});
    drain();
}

// Takes up what the server sent, in order, until the board has something
// to show: the dice, a walk, a card, a notice. A state first has its
// notices told, and comes into view once they have been seen.
void GameController::drain()
{
    if (m_draining)
        return;
    m_draining = true;
    while (!m_inbox.isEmpty() && !m_boardBusy && !m_paused) {
        if (!m_inbox.first().isState) {
            const QJsonObject ev = m_inbox.takeFirst().data;
            onEvent(ev);
        } else if (!m_inbox.first().flushed) {
            m_inbox.first().flushed = true;
            const GameState next = GameState::fromJson(m_inbox.first().data);
            flushNotices(false, &next);
            m_newDebtors.clear();
        } else {
            const QJsonObject state = m_inbox.takeFirst().data;
            onState(state);
        }
    }
    // Events with no state after them yet: their lines when they are done.
    if (m_inbox.isEmpty() && !m_boardBusy && !m_paused)
        releaseHeld();
    m_draining = false;
    sendBusyState();
}

void GameController::releaseHeld()
{
    const QList<std::function<void()>> held = std::exchange(m_held, {});
    for (const auto &f : held)
        f();
}

void GameController::sendChat(const QString &text, const QVariantList &to)
{
    QList<PlayerId> ids;
    for (const QVariant &v : to)
        ids.append(v.toInt());
    if (net::GameClient *c = chatClient(); c && !text.trimmed().isEmpty())
        c->sendChat(text.trimmed(), ids);
}

void GameController::onChat(const QJsonObject &message)
{
    const int id = message.value(QStringLiteral("id")).toInt();
    if (m_chatIds.contains(id))
        return;
    m_chatIds.insert(id);
    const int from = message.value(QStringLiteral("from")).toInt(NoPlayer);
    QVariantList to;
    QStringList toNames;
    for (const QJsonValue &v : message.value(QStringLiteral("to")).toArray()) {
        to.append(v.toInt());
        toNames.append(playerName(v.toInt()));
    }
    const Player *p = m_state.findPlayer(from);
    m_chat.append(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("from"), from},
        {QStringLiteral("fromName"), message.value(QStringLiteral("fromName")).toString()},
        {QStringLiteral("text"), message.value(QStringLiteral("text")).toString()},
        {QStringLiteral("to"), to},
        {QStringLiteral("toNames"), toNames.join(QStringLiteral(", "))},
        {QStringLiteral("color"), p ? markerColor(p->marker) : QString()},
        {QStringLiteral("own"), from != NoPlayer && clientFor(from) != nullptr},
    });
    while (m_chat.size() > 300)
        m_chat.removeFirst();
    emit chatChanged();
}

bool GameController::localTurn() const
{
    return m_inGame && clientFor(m_state.currentPlayerId()) != nullptr;
}

// ---------------------------------------------------------------- incoming

void GameController::onLobby(const QJsonObject &lobby)
{
    const QString game = lobby.value(QStringLiteral("game")).toString();
    const GameRecords known = records();
    m_lobbyResumed = lobby.value(QStringLiteral("resumed")).toBool();
    const bool open = !m_lobbyResumed && !lobby.value(QStringLiteral("started")).toBool();
    QSet<int> here;
    bool host = false;
    for (const auto &c : m_clients) {
        here.insert(c->clientId());
        host = host || c->isHost();
    }
    QString given; // the piece the server gave the player who asked for m_wantedMarker
    m_lobbySeats.clear();
    for (const QJsonValue &v : lobby.value(QStringLiteral("seats")).toArray()) {
        QVariantMap seat = v.toObject().toVariantMap();
        const bool ai = seat.value(QStringLiteral("ai")).toBool();
        const int client = seat.value(QStringLiteral("clientId"), -1).toInt();
        seat.insert(QStringLiteral("canChange"), open && (ai ? host : here.contains(client)));
        if (!ai && primary() && client == primary()->clientId())
            given = seat.value(QStringLiteral("marker")).toString();
        // Whether this computer can take the seat: with its key, or on a
        // server only this computer reaches.
        seat.insert(QStringLiteral("keyHere"), !seat.value(QStringLiteral("keyed")).toBool() || (m_server && !m_lan)
                                                   || !known.key(game, seat.value(QStringLiteral("name")).toString()).isEmpty());
        m_lobbySeats.append(seat);
    }
    const bool otherPiece = !m_wantedMarker.isEmpty() && !given.isEmpty() && given != m_wantedMarker;
    if (!given.isEmpty())
        m_wantedMarker.clear();
    const QString fingerprint = lobby.value(QStringLiteral("fingerprint")).toString();
    const bool altered = m_lobbyResumed && !fingerprint.isEmpty() && known.knows(game) && !known.sawSave(game, fingerprint);
    const bool warn = altered && !m_saveAltered;
    m_saveAltered = altered;
    emit lobbyChanged();
    if (warn)
        emit notify(tr("This save was not made while you were at the table: it may have been changed."));
    // In the lobby's status line: the menu window has no room for notices.
    if (otherPiece)
        setStatus(tr("Someone already had the piece you chose, so you got another one. You can change it below."));
    // The players' levels come from the seats.
    if (m_state.phase != Phase::Lobby)
        emit stateChanged();
}

namespace {
// What differs between two JSON values, as paths ("players[2].cash") with
// both values, for the fair play dialog; at most `limit`.
void jsonDiff(const QJsonValue &a, const QJsonValue &b, const QString &path, QVariantList &out, int limit)
{
    if (out.size() >= limit || a == b)
        return;
    const auto shown = [](const QJsonValue &v) {
        QString text = v.isUndefined() ? QStringLiteral("–")
                     : v.isString()    ? v.toString()
                     : v.isObject()    ? QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact))
                     : v.isArray()     ? QString::fromUtf8(QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact))
                                       : QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact).mid(1).chopped(1));
        if (text.size() > 120)
            text = text.left(119) + QChar(0x2026);
        return text;
    };
    if (a.isObject() && b.isObject()) {
        const QJsonObject ao = a.toObject(), bo = b.toObject();
        QStringList keys = ao.keys() + bo.keys();
        keys.removeDuplicates();
        keys.sort();
        for (const QString &k : std::as_const(keys))
            jsonDiff(ao.value(k), bo.value(k), path.isEmpty() ? k : path + QLatin1Char('.') + k, out, limit);
        return;
    }
    if (a.isArray() && b.isArray() && a.toArray().size() == b.toArray().size()) {
        const QJsonArray aa = a.toArray(), ba = b.toArray();
        for (qsizetype i = 0; i < aa.size(); ++i)
            jsonDiff(aa.at(i), ba.at(i), QStringLiteral("%1[%2]").arg(path).arg(i), out, limit);
        return;
    }
    out.append(QVariantMap{{QStringLiteral("name"), path}, {QStringLiteral("seen"), shown(a)}, {QStringLiteral("replayed"), shown(b)}});
}
} // namespace

// The game is over: played through again from the seeds, is it what this
// computer saw? A game hosted here needs no check.
void GameController::onAudit(const QJsonObject &audit)
{
    const fairplay::Record &record = primary()->fairRecord();
    if (m_server || !record.recording)
        return;
    using fairplay::Verdict;
    const fairplay::Check check = fairplay::verify(audit, record);
    m_fairPlayOk = check.verdict == Verdict::Fair;
    switch (check.verdict) {
    case Verdict::Fair:
        m_fairPlay = tr("Fair play: every throw and card came from seeds all the players drew together, and the game went by the rules.");
        break;
    case Verdict::WrongSecret:
        m_fairPlay = tr("Fair play check failed: the host's secret is not the one it promised before the game.");
        break;
    case Verdict::ContributionMissing:
        m_fairPlay = tr("Fair play check failed: your part of the seed was left out.");
        break;
    case Verdict::OtherSave:
        m_fairPlay = tr("Fair play check failed: the game did not go on from the save shown in the lobby.");
        break;
    case Verdict::CannotReplay:
        m_fairPlay = tr("Fair play check failed: the game could not be played through again.");
        break;
    case Verdict::EventsDiffer:
        m_fairPlay = check.type == QLatin1StringView("diceRolled") ? tr("Fair play check failed: a throw of the dice was not what the seeds give.")
                   : check.type == QLatin1StringView("cardDrawn")  ? tr("Fair play check failed: a card drawn was not the one the seeds give.")
                                                                   : tr("Fair play check failed: the game played through again differs from what you saw (event %1).").arg(check.event + 1);
        break;
    case Verdict::StateDiffers:
        m_fairPlay = tr("Fair play check failed: the game played through again ends differently.");
        break;
    }
    qInfo("fair play: %s", qPrintable(m_fairPlay));
    appendLog(m_fairPlay, false);
    if (!m_fairPlayOk) {
        // What differs, and everything needed to play the game through
        // again elsewhere: written down to find out why.
        if (check.verdict == Verdict::EventsDiffer)
            qWarning("fair play: event %d (%s) as seen: %s; played through again: %s", check.event + 1, qPrintable(check.type),
                     QJsonDocument(check.seen).toJson(QJsonDocument::Compact).constData(),
                     QJsonDocument(check.replayed).toJson(QJsonDocument::Compact).constData());
        QJsonObject report = fairplay::report(check, audit, record);
        report.insert(QStringLiteral("client"),
                      QJsonObject{{QStringLiteral("version"), QCoreApplication::applicationVersion()},
                                  {QStringLiteral("system"), QSysInfo::prettyProductName()},
                                  {QStringLiteral("cpu"), QSysInfo::currentCpuArchitecture()},
                                  {QStringLiteral("build"), QSysInfo::buildAbi()},
                                  {QStringLiteral("qt"), QString::fromLatin1(qVersion())},
                                  {QStringLiteral("time"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}});
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/fairplay");
        const QString path = dir + QStringLiteral("/fairplay-%1.json")
                                       .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
        QFile file(path);
        QString saved;
        if (QDir().mkpath(dir) && file.open(QIODevice::WriteOnly)) {
            file.write(QJsonDocument(report).toJson());
            file.close();
            saved = QDir::toNativeSeparators(path);
            qInfo("fair play: details in %s", qPrintable(path));
            appendLog(tr("The details of the check are saved in %1.").arg(saved), false);
        } else {
            qWarning("fair play: cannot write %s", qPrintable(path));
        }

        // For the dialog: what differs, field by field.
        QVariantList fields;
        if (check.verdict == Verdict::EventsDiffer || check.verdict == Verdict::StateDiffers)
            jsonDiff(check.seen, check.replayed, {}, fields, 20);
        const QString event = check.verdict == Verdict::EventsDiffer ? tr("Event %1: %2").arg(check.event + 1).arg(check.type) : QString();
        m_fairPlayDetails = {{QStringLiteral("event"), event}, {QStringLiteral("fields"), fields}, {QStringLiteral("file"), saved}};
        QStringList text{m_fairPlay};
        if (!event.isEmpty())
            text << event;
        for (const QVariant &f : std::as_const(fields)) {
            const QVariantMap m = f.toMap();
            text << QStringLiteral("  %1: %2 / %3").arg(m.value(QStringLiteral("name")).toString(),
                                                    m.value(QStringLiteral("seen")).toString(),
                                                    m.value(QStringLiteral("replayed")).toString());
        }
        const QJsonObject client = report.value(QStringLiteral("client")).toObject();
        text << QStringLiteral("Finans %1, %2, %3, Qt %4")
                    .arg(client.value(QStringLiteral("version")).toString(), client.value(QStringLiteral("system")).toString(),
                         client.value(QStringLiteral("cpu")).toString(), client.value(QStringLiteral("qt")).toString());
        if (!saved.isEmpty())
            text << saved;
        m_fairPlayText = text.join(QLatin1Char('\n'));
    }
    emit fairPlayChanged();
}

void GameController::copyFairPlayDetails() const
{
    if (!m_fairPlayText.isEmpty())
        QGuiApplication::clipboard()->setText(m_fairPlayText);
}

QVariantMap GameController::aboutInfo() const
{
    return {{QStringLiteral("version"), QCoreApplication::applicationVersion()},
            {QStringLiteral("qt"), QString::fromLatin1(qVersion())},
            {QStringLiteral("system"), QSysInfo::prettyProductName()},
            {QStringLiteral("cpu"), QSysInfo::currentCpuArchitecture()},
            {QStringLiteral("build"), QSysInfo::buildAbi()},
            {QStringLiteral("protocol"), protocol::Version},
            {QStringLiteral("saveFile"), server::GameServer::SaveFileVersion}};
}

void GameController::copyAboutInfo() const
{
    const QVariantMap a = aboutInfo();
    const auto value = [&a](const char *key) { return a.value(QString::fromLatin1(key)).toString(); };
    QGuiApplication::clipboard()->setText(QStringLiteral("Finans %1\nQt %2\nSystem: %3\nCPU: %4\nBuilt for: %5\n"
                                                         "Network protocol: %6\nSave files: %7\n")
                                              .arg(value("version"), value("qt"), value("system"), value("cpu"),
                                                   value("build"), value("protocol"), value("saveFile")));
}

void GameController::showFairPlayFile() const
{
    const QString file = m_fairPlayDetails.value(QStringLiteral("file")).toString();
    if (!file.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(file).absolutePath()));
}

void GameController::onState(const QJsonObject &state)
{
    m_state = GameState::fromJson(state);
    m_eventVehicles.clear();
    const int oldCount = static_cast<int>(m_players.size());
    m_players.clear();
    for (const Player &p : m_state.players)
        m_players.append(player(p.id));
    if (oldCount != m_players.size())
        emit playerCountChanged();
    // Its notices were told (drain); what it says in the log comes with it.
    releaseHeld();
    emit stateChanged();
    setInGame(m_state.phase != Phase::Lobby);
}

void GameController::addLevel(QVariantMap &map, int id, bool ai) const
{
    // The seats are in player order; a person's seat taken over by the
    // computer has no level.
    const QString level = ai ? m_lobbySeats.value(id).toMap().value(QStringLiteral("level")).toString() : QString();
    static const QStringList order{QStringLiteral("easy"), QStringLiteral("normal"), QStringLiteral("hard"), QStringLiteral("expert")};
    map.insert(QStringLiteral("level"), level);
    map.insert(QStringLiteral("levelName"), level.isEmpty() ? QString() : aiLevelName(level));
    map.insert(QStringLiteral("levelRank"), static_cast<int>(order.indexOf(level) + 1));
}

QVariantMap GameController::player(int id) const
{
    const Player *p = m_state.findPlayer(id);
    if (!p)
        return {};
    int owned = 0;
    for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it)
        owned += it.value() == id ? 1 : 0;
    const Deed *vehicle = p->vehicle.isEmpty() ? nullptr : m_deeds.byId(p->vehicle);
    QVariantMap map{
        {QStringLiteral("vehicle"), vehicle ? deedName(vehicle) : QString()},
        {QStringLiteral("prisonPending"), p->prisonPending},
        {QStringLiteral("cartel"), !m_state.cartel.has(p->id) ? QString()
                                   : m_state.cartel.director == p->id ? QStringLiteral("director") : QStringLiteral("member")},
        {QStringLiteral("id"), p->id},
        {QStringLiteral("name"), p->name},
        {QStringLiteral("marker"), p->marker},
        {QStringLiteral("color"), markerColor(p->marker)},
        {QStringLiteral("ai"), p->ai},
        {QStringLiteral("local"), clientFor(p->id) != nullptr},
        {QStringLiteral("position"), p->position},
        {QStringLiteral("cash"), static_cast<double>(p->cash)},
        {QStringLiteral("deposit"), static_cast<double>(p->deposit)},
        {QStringLiteral("skipTurns"), p->skipTurns},
        {QStringLiteral("laps"), p->laps},
        {QStringLiteral("bankrupt"), p->bankrupt},
        {QStringLiteral("stocks"), static_cast<int>(p->stocks.size())},
        {QStringLiteral("bonds"), static_cast<int>(p->bonds.size())},
        {QStringLiteral("permits"), p->permits.join(QStringLiteral(", "))},
        // Used this turn: back to the bank when it ends (rule h).
        {QStringLiteral("permitsInUse"), p->permitsInUse.join(QStringLiteral(", "))},
        {QStringLiteral("properties"), owned},
        {QStringLiteral("total"), static_cast<double>(netWorth(*p))},
    };
    addLevel(map, id, p->ai);
    return map;
}

QString GameController::rulesText(const QColor &headingColor) const
{
    // In the language chosen, or else in English.
    QFile f(QStringLiteral(":/finans/rules/rules_%1.md").arg(m_language));
    if (!f.exists())
        f.setFileName(QStringLiteral(":/finans/rules/rules_en.md"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning("Cannot open %s", qPrintable(f.fileName()));
        return {};
    }
    QTextDocument doc;
    QFont font = doc.defaultFont();
    font.setPixelSize(15);
    doc.setDefaultFont(font);
    doc.setMarkdown(QString::fromUtf8(f.readAll()));
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
        QTextCursor c(b);
        QTextBlockFormat fmt = b.blockFormat();
        const bool heading = fmt.headingLevel() > 0;
        fmt.setTopMargin(heading ? 14 : 0);
        fmt.setBottomMargin(heading ? 4 : 9);
        c.setBlockFormat(fmt);
        if (heading && headingColor.isValid()) {
            c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            QTextCharFormat colour;
            colour.setForeground(headingColor);
            c.mergeCharFormat(colour);
        }
    }
    return doc.toHtml();
}

Money GameController::plotValue(int number) const
{
    const Square &sq = m_board.square(number);
    const Deed *deed = deedAt(number);
    const bool built = m_state.buildings.value(number, 0) > 0 && deed;
    // Koncernen's price covers its three plots.
    const bool group = deed && deed->kind == QLatin1StringView("group");
    const Money price = group ? deed->price.value_or(0) / qMax<qsizetype>(1, deed->squares.size()) : sq.price;
    return price + (built ? deed->buildCost : 0);
}

Money GameController::netWorth(const Player &p) const
{
    Money total = p.cash + p.deposit - p.bill - p.billDue;
    for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
        if (it.value() == p.id && it.key() >= 1 && it.key() <= m_board.size())
            total += plotValue(it.key()) - m_state.mortgages.value(it.key(), 0);
    }
    for (const StockType &t : m_securities.stocks)
        total += p.stocks.contains(t.id) ? t.face : 0;
    for (const BondType &t : m_securities.bonds)
        total += p.bonds.contains(t.id) ? t.face : 0;
    return total;
}

QVariantMap GameController::assets(int id) const
{
    const Player *p = m_state.findPlayer(id);
    if (!p)
        return {};
    QVariantList plots;
    Money plotTotal = 0;
    Money loanTotal = 0;
    for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
        if (it.value() != id || it.key() < 1 || it.key() > m_board.size())
            continue;
        const Square &sq = m_board.square(it.key());
        const Deed *deed = deedAt(sq.number);
        const bool built = m_state.buildings.value(sq.number, 0) > 0 && deed;
        const bool group = deed && deed->kind == QLatin1StringView("group");
        const Money value = plotValue(sq.number);
        const Money loan = m_state.mortgages.value(sq.number, 0);
        plotTotal += value;
        loanTotal += loan;
        plots.append(QVariantMap{
            {QStringLiteral("number"), sq.number},
            {QStringLiteral("name"), group ? tr("%1 (Koncernen)").arg(sq.name.in(m_language)) : sq.name.in(m_language)},
            {QStringLiteral("group"), sq.group},
            {QStringLiteral("price"), static_cast<double>(value)},
            {QStringLiteral("building"), built ? buildingPhrase(deed->building, BuildingPhrase::With) : QString()},
            {QStringLiteral("mortgaged"), loan > 0},
            {QStringLiteral("loan"), static_cast<double>(loan)}, // what redeeming it costs
        });
    }

    // One row per company and face value, in the order of the securities
    // data; two certificates of the same value share a row.
    QVariantList stocks;
    Money stockValue = 0;
    Money stockDividend = 0; // the dividends printed on the shares
    for (const StockType &t : m_securities.stocks) {
        if (!p->stocks.contains(t.id))
            continue;
        stockValue += t.face;
        stockDividend += t.dividend;
        if (!stocks.isEmpty()) {
            QVariantMap last = stocks.last().toMap();
            if (last.value(QStringLiteral("company")).toString() == t.company
                && last.value(QStringLiteral("face")).toDouble() == static_cast<double>(t.face)) {
                last[QStringLiteral("count")] = last.value(QStringLiteral("count")).toInt() + 1;
                stocks.last() = last;
                continue;
            }
        }
        stocks.append(QVariantMap{
            {QStringLiteral("company"), t.company},
            {QStringLiteral("companyName"), t.companyName.in(m_language)},
            {QStringLiteral("face"), static_cast<double>(t.face)},
            {QStringLiteral("percent"), t.percent},
            {QStringLiteral("count"), 1},
        });
    }
    // Bonds are numbered (the draws pick numbers), so one row each.
    QVariantList bonds;
    Money bondValue = 0;
    for (const BondType &t : m_securities.bonds) {
        if (!p->bonds.contains(t.id))
            continue;
        bondValue += t.face;
        bonds.append(QVariantMap{
            {QStringLiteral("id"), t.id},
            {QStringLiteral("number"), t.number},
            {QStringLiteral("face"), static_cast<double>(t.face)},
            {QStringLiteral("free"), t.free},
        });
    }

    QVariantMap map{
        {QStringLiteral("id"), p->id},
        {QStringLiteral("name"), p->name},
        {QStringLiteral("marker"), p->marker},
        {QStringLiteral("cash"), static_cast<double>(p->cash)},
        {QStringLiteral("deposit"), static_cast<double>(p->deposit)},
        {QStringLiteral("permits"), p->permits},
        {QStringLiteral("permitsInUse"), p->permitsInUse},
        {QStringLiteral("vehicle"), p->vehicle.isEmpty() ? QString() : deedName(m_deeds.byId(p->vehicle))},
        // The square of the place the ticket is for, or 0.
        {QStringLiteral("vehicleSquare"), [&] {
             const Deed *d = p->vehicle.isEmpty() ? nullptr : m_deeds.byId(p->vehicle);
             return d && !d->squares.isEmpty() ? d->squares.constFirst() : 0;
         }()},
        {QStringLiteral("cards"), [&] {
             QStringList l;
             for (const QString &c : p->cards)
                 l.append(cardTitle(c));
             return l;
         }()},
        {QStringLiteral("cardIds"), p->cards},
        {QStringLiteral("bill"), static_cast<double>(p->bill + p->billDue)},
        {QStringLiteral("cartel"), !m_state.cartel.has(p->id) ? QString()
                                   : m_state.cartel.director == p->id ? QStringLiteral("director") : QStringLiteral("member")},
        {QStringLiteral("plots"), plots},
        {QStringLiteral("stocks"), stocks},
        {QStringLiteral("bonds"), bonds},
        {QStringLiteral("plotValue"), static_cast<double>(plotTotal)},
        {QStringLiteral("stockValue"), static_cast<double>(stockValue)},
        {QStringLiteral("stockDividend"), static_cast<double>(stockDividend)},
        {QStringLiteral("bondValue"), static_cast<double>(bondValue)},
        {QStringLiteral("loans"), static_cast<double>(loanTotal)},
        {QStringLiteral("total"), static_cast<double>(netWorth(*p))},
        {QStringLiteral("ai"), p->ai},
    };
    addLevel(map, id, p->ai);
    return map;
}

void GameController::onEvent(const QJsonObject &ev)
{
    const QString type = ev.value(QStringLiteral("type")).toString();
    const int player = ev.value(QStringLiteral("player")).toInt(NoPlayer);
    // What happened before a card, a draw or a gratuity is told before it:
    // the bond bought on square 59 before its draw.
    if (type == QLatin1StringView("cardDrawn") || type == QLatin1StringView("bondDraw") || type == QLatin1StringView("gratuity"))
        flushNotices(true);
    if (type == QLatin1StringView("inDebt"))
        m_newDebtors.insert(player);
    if (type == QLatin1StringView("vehicleReturned")) {
        m_eventVehicles.insert(player, QString());
    } else if (type == QLatin1StringView("ticketBought")) {
        const Deed *deed = deedAt(ev.value(QStringLiteral("square")).toInt());
        if (deed && deed->jumpTo == 0)
            m_eventVehicles.insert(player, deed->id);
    }
    // Before the card or draw it belongs to, so that it is heard as that shows.
    // A bankruptcy or the end of the game is heard as it comes into view.
    if (const QString sound = soundFor(ev); !sound.isEmpty()) {
        if (type == QLatin1StringView("bankrupt") || type == QLatin1StringView("gameOver"))
            m_held.append([this, sound] { emit soundCue(sound); });
        else
            emit soundCue(sound);
    }
    if (type == QLatin1StringView("moved")) {
        emit playerMoved(player, toVariantList(ev.value(QStringLiteral("path")).toArray()),
                         ev.value(QStringLiteral("reason")).toString());
    } else if (type == QLatin1StringView("diceRolled")) {
        emit diceRolled(player, toVariantList(ev.value(QStringLiteral("dice")).toArray()));
    } else if (type == QLatin1StringView("cardDrawn")) {
        const QString deck = ev.value(QStringLiteral("deck")).toString();
        emit cardDrawn(player, deck, drawnCardText(ev, QStringLiteral("title")), drawnCardText(ev, QStringLiteral("text")));
    } else if (type == QLatin1StringView("bondDraw")) {
        emit bondDrawn(ev.value(QStringLiteral("kind")).toString(), toVariantList(ev.value(QStringLiteral("dice")).toArray()),
                       toVariantList(ev.value(QStringLiteral("numbers")).toArray()),
                       toVariantList(ev.value(QStringLiteral("prizes")).toArray()),
                       toVariantList(ev.value(QStringLiteral("winners")).toArray()),
                       toVariantList(ev.value(QStringLiteral("inPrison")).toArray()));
    } else if (type == QLatin1StringView("gratuity")) {
        emit gratuityPaid(player, toVariantList(ev.value(QStringLiteral("dice")).toArray()),
                          ev.value(QStringLiteral("amount")).toDouble(), ev.value(QStringLiteral("bonus")).toDouble(),
                          ev.value(QStringLiteral("lowestDieOnly")).toBool());
    }
    m_held.append([this, ev] { reportBankDeal(ev); });
    noteEvent(ev);
    const QString line = describeEvent(ev);
    if (line.isEmpty())
        return;
    // What every turn has, or what shows elsewhere as it happens: not for
    // the status bar.
    static const QStringList routine = {
        QStringLiteral("turnStarted"), QStringLiteral("diceRolled"), QStringLiteral("moved"),
        QStringLiteral("buyOffered"), QStringLiteral("bidPlaced"), QStringLiteral("choiceOffered"),
    };
    const bool forStatus = !routine.contains(type);
    m_held.append([this, line, forStatus] { appendLog(line, forStatus); });
}

// What happened to a player that they did not choose, for the notice
// dialog: told when the state it leads to comes (flushNotices).
void GameController::noteEvent(const QJsonObject &ev)
{
    const QString type = ev.value(QStringLiteral("type")).toString();
    const auto is = [&type](const char *t) { return type == QLatin1StringView(t); };
    const int player = ev.value(QStringLiteral("player")).toInt(NoPlayer);
    const int sq = ev.value(QStringLiteral("square")).toInt();
    // The cause of what follows, for the events that do not name it.
    if (is("turnStarted")) {
        m_cause.clear();
        m_causeByCard = false;
        m_causeCard.clear();
    } else if (is("landed")) {
        m_cause = squareName(sq);
        m_causeByCard = false;
        m_causeCard.clear();
    } else if (is("cardDrawn")) {
        m_causeCard = ev.value(QStringLiteral("card")).toString();
        m_cause = tr("A card from %1").arg(ev.value(QStringLiteral("deck")).toString() == QLatin1StringView("borstips")
                                               ? tr("Börstips") : tr("Finanstidningen"));
        m_causeByCard = true;
    }
    QString cause = m_cause;
    bool byCard = m_causeByCard;
    if (ev.contains(QStringLiteral("deck"))) {
        cause = tr("A card from %1").arg(ev.value(QStringLiteral("deck")).toString() == QLatin1StringView("borstips")
                                              ? tr("Börstips") : tr("Finanstidningen"));
        byCard = true;
    } else if (sq > 0 && (is("cashTransferred") || is("cashChanged") || is("poolCollected"))) {
        cause = squareName(sq);
        byCard = false;
    }
    const int actor = m_state.currentPlayerId();
    // For a person here, all; for anyone else, only on their own turn: not
    // the entrance every other player pays when one lands on 21–23.
    const auto note = [&](int who, const char *kind, const QString &item, Money amount = 0, const QString &detail = {}) {
        if (m_state.findPlayer(who) && (who == actor || personHere(who))) {
            m_notices.append({who, QString::fromLatin1(kind), cause, item, static_cast<double>(amount), actor, byCard, NoPlayer, {}});
            m_notices.last().detail = detail;
        }
    };

    // Money: what a square or a card made a player pay (not what they
    // chose, such as a ticket or bail), and what they were paid, by another
    // player or by the bank. The gratuity and the prizes of a bond draw
    // have dialogs of their own.
    static const QStringList compulsory = {
        QStringLiteral("rent"), QStringLiteral("entrance"), QStringLiteral("bill"), QStringLiteral("levy"),
        QStringLiteral("inheritanceTax"), QStringLiteral("propertyTax"), QStringLiteral("repairs"),
        QStringLiteral("stockLosses"), QStringLiteral("freeBond"), QStringLiteral("dividend"), QStringLiteral("card"),
    };
    static const QStringList fromBank = {
        QStringLiteral("dividend"), QStringLiteral("interest"), QStringLiteral("card"), QStringLiteral("bill"),
        QStringLiteral("bail"),
    };
    const QString reason = ev.value(QStringLiteral("reason")).toString();
    if (is("rentDue"))
        m_rentDiscount = ev.value(QStringLiteral("discountPercent")).toInt();
    if (is("cashTransferred")) {
        const int from = ev.value(QStringLiteral("from")).toInt(NoPlayer);
        const int to = ev.value(QStringLiteral("to")).toInt(NoPlayer);
        const Money paid = ev.value(QStringLiteral("amount")).toInteger();
        if (paid > 0 && to != NoPlayer && to != from) {
            // Between two players: one notice for both ("Adam pays Bertil"),
            // told from a person here, else from the player whose turn it
            // is, who may pay or be paid by several ("pays", "gets"). Not
            // what a person here chose to pay another player (a ticket),
            // but a ticket the owner chose to sell them, which they must buy.
            const bool forced = ev.value(QStringLiteral("forced")).toBool();
            const bool chosenHere = !compulsory.contains(reason) && !forced && personHere(from) && !personHere(to);
            const bool shown = from == actor || to == actor || personHere(from) || personHere(to);
            if (!chosenHere && shown && m_state.findPlayer(from) && m_state.findPlayer(to)) {
                const int hub = personHere(from) ? from : personHere(to) ? to : to == actor ? to : from;
                const QString out = paymentItem(ev, false);
                const QString in = paymentItem(ev, true);
                const double owed = static_cast<double>(ev.value(QStringLiteral("owed")).toInteger());
                const bool rent = reason == QLatin1StringView("rent");
                const int discount = rent ? std::exchange(m_rentDiscount, 0) : 0;
                if (hub == from)
                    m_notices.append({from, QStringLiteral("pays"), cause, out, static_cast<double>(paid), actor, byCard, to, in, forced, owed, rent, discount});
                else
                    m_notices.append({to, QStringLiteral("gets"), cause, in, static_cast<double>(paid), actor, byCard, from, out, forced, owed, rent, discount});
            }
        } else if (paid > 0 && compulsory.contains(reason)) {
            note(from, "paid", paymentItem(ev, false), paid, chargeDetail(reason, from));
        }
    } else if (is("cashChanged")) {
        const Money delta = ev.value(QStringLiteral("delta")).toInteger();
        if (delta < 0 && compulsory.contains(reason))
            note(player, "paid", paymentItem(ev, false), -delta, chargeDetail(reason, player));
        else if (delta > 0 && (fromBank.contains(reason) || (reason == QLatin1StringView("bondPrize") && ev.contains(QStringLiteral("deck")))))
            note(player, "received", paymentItem(ev, true), delta);
    } else if (is("poolCollected")) {
        note(player, "received", tr("Entrance money waiting at %1").arg(squareLabel(sq)), ev.value(QStringLiteral("amount")).toInteger());
    }
    // Securities, permits and plots that come or go.
    else if (is("stockReceived")) {
        note(player, "gained", stockName(ev.value(QStringLiteral("stock")).toString()));
    } else if (is("bondReceived")) {
        note(player, "gained", bondName(ev.value(QStringLiteral("bond")).toString()));
    } else if (is("permitGranted")) {
        note(player, "gained", tr("Site permit %1").arg(ev.value(QStringLiteral("permit")).toString()));
    } else if (is("inheritedLotReceived")) {
        note(player, "gained", tr("The inherited plot, %1").arg(squareLabel(sq)));
    } else if (is("inheritedLotPassed")) {
        const int to = ev.value(QStringLiteral("to")).toInt(NoPlayer);
        note(player, "lost", tr("The inherited plot, %1, to %2").arg(squareLabel(sq), playerName(to)));
        note(to, "gained", tr("The inherited plot, %1, from %2").arg(squareLabel(sq), playerName(player)));
    } else if (is("permitUsed")) {
        note(player, "returned", tr("Site permit %1, used").arg(ev.value(QStringLiteral("permit")).toString()));
    } else if (is("stockReturned")) {
        note(player, "returned", stockName(ev.value(QStringLiteral("stock")).toString()));
    } else if (is("stocksForfeited")) {
        for (const QJsonValue &v : ev.value(QStringLiteral("stocks")).toArray())
            note(player, "lost", tr("%1, without compensation").arg(stockName(v.toString())));
    } else if (is("buildingsLost")) {
        for (const QJsonValue &v : ev.value(QStringLiteral("squares")).toArray()) {
            const Deed *d = deedAt(v.toInt());
            note(player, "lost", buildingPhrase(d ? d->building : QString(), BuildingPhrase::On, squareLabel(v.toInt())));
        }
    } else if (is("groupDissolved")) {
        note(player, "lost", tr("Koncernen, dissolved"));
    }
    // Prison.
    else if (is("imprisoned")) {
        const int turns = ev.value(QStringLiteral("turns")).toInt();
        note(player, "prison", personHere(player) ? tr("You go to prison and miss %1 throws.").arg(turns)
                                                  : tr("%1 goes to prison and misses %2 throws.").arg(playerName(player)).arg(turns));
    } else if (is("prisonAvoided")) {
        note(player, "prison", personHere(player) ? tr("You show the card and stay out of prison.")
                                                  : tr("%1 shows the card and stays out of prison.").arg(playerName(player)));
    } else if (is("auctionStarted") || is("cardAuctionStarted")) {
        m_myBids.clear();
    } else if (is("auctionWon") || is("auctionUnsold") || is("cardSold") || is("cardUnsold")) {
        // An auction's result, for a person here who bid and did not win:
        // who did, and for how much; their own bid alongside.
        const bool sold = is("auctionWon") || is("cardSold");
        const Money amount = ev.value(QStringLiteral("amount")).toInteger();
        const QString card = ev.value(QStringLiteral("card")).toString();
        QString sentence;
        if (is("auctionWon"))
            sentence = tr("%1 won the bond auction: %2 for %3.")
                           .arg(playerName(player), bondName(ev.value(QStringLiteral("bond")).toString()), formatMoney(amount));
        else if (is("cardSold"))
            sentence = tr("%1 won the auction for the card %2, for %3.").arg(playerName(player), cardTitle(card), formatMoney(amount));
        else if (is("auctionUnsold"))
            sentence = tr("Nobody bid, so the bond stays in the bank.");
        else
            sentence = tr("Nobody bid for the card %1, so %2 keeps it.").arg(cardTitle(card), playerName(player));
        for (auto it = m_myBids.cbegin(); it != m_myBids.cend(); ++it) {
            if ((sold && it.key() == player) || !personHere(it.key()) || !m_state.findPlayer(it.key()))
                continue;
            // The tie goes to the bidder nearest in turn order.
            const QString line = sold && it.value() == amount ? sentence + u' ' + tr("Your bid was as high, but the winner came first in turn order.")
                                                                : sentence;
            m_notices.append({it.key(), QStringLiteral("auction"), cause, line, static_cast<double>(it.value()), actor, false,
                              NoPlayer, {}});
        }
        m_myBids.clear();
    }
    // What a computer player, or a person elsewhere, buys and builds: a
    // person here knows what they chose.
    else if (!personHere(player)) {
        const Money price = ev.value(QStringLiteral("price")).toInteger();
        cause.clear();
        if (is("propertyBought"))
            note(player, "bought", squareLabel(sq), price);
        else if (is("groupBought"))
            note(player, "bought", tr("Koncernen"), price);
        else if (is("stockBought"))
            note(player, "bought", stockName(ev.value(QStringLiteral("stock")).toString()), price);
        else if (is("bondBought"))
            note(player, "bought", bondName(ev.value(QStringLiteral("bond")).toString()), price);
        else if (is("auctionWon"))
            note(player, "bought", tr("A bond at the auction"), ev.value(QStringLiteral("amount")).toInteger());
        else if (is("built"))
            note(player, "built", buildingPhrase(ev.value(QStringLiteral("building")).toString(), BuildingPhrase::On, squareLabel(sq)), price);
    }
}

bool GameController::personHere(int id) const
{
    const Player *p = m_state.findPlayer(id);
    return p && !p->ai && clientFor(id);
}

void GameController::flushNotices(bool midway, const GameState *next)
{
    // Midway through the events the state is not yet the one they lead to:
    // a debt is known by its event.
    const GameState &after = next ? *next : m_state;
    const auto inDebt = [this, &after](int id) { return after.debtOf(id) || m_newDebtors.contains(id); };
    for (auto it = m_debtCauses.begin(); !midway && it != m_debtCauses.end();) {
        if (after.debtOf(it.key()))
            ++it;
        else
            it = m_debtCauses.erase(it);
    }
    // A person here who must pay for something sees their own payment, not
    // what the others pay for the same (the entrance everyone pays).
    const auto paying = [](const Notice &n) { return n.kind == QLatin1StringView("paid") || n.kind == QLatin1StringView("pays"); };
    QSet<QString> paidHere;
    for (const Notice &n : std::as_const(m_notices)) {
        if (paying(n) && personHere(n.player))
            paidHere.insert(n.cause);
    }
    m_notices.removeIf([&](const Notice &n) { return paying(n) && !personHere(n.player) && paidHere.contains(n.cause); });
    // One dialog for each player and kind, with all of that kind; or, a
    // person here in debt, the debt dialog tells what they paid.
    while (!m_notices.isEmpty()) {
        const Notice first = m_notices.first();
        const int who = first.player;
        QStringList items;
        QVariantList lines;
        double total = 0;
        for (qsizetype i = 0; i < m_notices.size();) {
            const Notice &n = m_notices.at(i);
            if (n.player == who && n.kind == first.kind) {
                items << n.item;
                lines << QVariantMap{{QStringLiteral("text"), n.item}, {QStringLiteral("amount"), n.amount},
                                     {QStringLiteral("detail"), n.detail}};
                total += n.amount;
                m_notices.removeAt(i);
            } else {
                ++i;
            }
        }
        // Told to a person here as "you"; on another player's turn, with
        // what that player did to make it happen.
        bool you = personHere(who);
        const QString name = playerName(who);
        const QString amount = formatMoney(static_cast<Money>(total));
        // Between two players, one payment: who pays whom, told once.
        // Several (a card that has every player pay one): as paid or received.
        QString kind = first.kind;
        QString intro;
        QString title = tr("Event");
        if ((kind == QLatin1StringView("pays") || kind == QLatin1StringView("gets")) && lines.size() == 1) {
            const bool pays = kind == QLatin1StringView("pays");
            const int from = pays ? who : first.other;
            const int to = pays ? first.other : who;
            const bool payerHere = personHere(from);
            const bool payeeHere = personHere(to);
            // The line as the payee sees it when here ("Rent from Adam for
            // ..."), else as the payer does ("Rent to Bertil for ...").
            const QString payerItem = pays ? first.item : first.otherItem;
            const QString payeeItem = pays ? first.otherItem : first.item;
            lines = {QVariantMap{{QStringLiteral("text"), payeeHere && !payerHere ? payeeItem : payerItem},
                                 {QStringLiteral("amount"), total}}};
            you = payerHere || payeeHere;
            title = payeeHere && !payerHere ? tr("Payment to you") : tr("Payment");
            if (first.discountPercent > 0 && first.discountPercent < 100) {
                // Rule s: the full rent, then the discount for the payer's
                // shares in the square.
                const Money due = static_cast<Money>(qMax(first.owed, total));
                const Money full = due * 100 / (100 - first.discountPercent);
                lines = {QVariantMap{{QStringLiteral("text"), lines.first().toMap().value(QStringLiteral("text"))},
                                     {QStringLiteral("amount"), static_cast<double>(full)}},
                         QVariantMap{{QStringLiteral("text"), tr("Share discount, %1 %").arg(first.discountPercent)},
                                     {QStringLiteral("amount"), static_cast<double>(due - full)}}};
                if (first.owed > total)
                    lines << QVariantMap{{QStringLiteral("text"), tr("Paid")}, {QStringLiteral("amount"), total}};
            }
            if (first.owed > total) {
                // Rule u: all the payer had, and then bankrupt; the full sum
                // owed and what was paid of it.
                const QString owed = formatMoney(static_cast<Money>(first.owed));
                if (first.discountPercent <= 0)
                    lines = {QVariantMap{{QStringLiteral("text"), lines.first().toMap().value(QStringLiteral("text"))},
                                         {QStringLiteral("amount"), first.owed}},
                             QVariantMap{{QStringLiteral("text"), tr("Paid")}, {QStringLiteral("amount"), total}}};
                if (payerHere && !payeeHere) {
                    kind = QStringLiteral("paid");
                    intro = (first.rent ? tr("You cannot pay the full rent of %1.").arg(owed)
                                        : tr("You cannot pay the full %1.").arg(owed))
                        + QLatin1Char(' ') + tr("%1 gets %2, all you have, and you go bankrupt.").arg(playerName(to), amount);
                } else if (payeeHere && !payerHere) {
                    kind = QStringLiteral("received");
                    intro = (first.rent ? tr("%1 cannot pay the full rent of %2.").arg(playerName(from), owed)
                                        : tr("%1 cannot pay the full %2.").arg(playerName(from), owed))
                        + QLatin1Char(' ') + tr("You get %1, all %2 has, and %2 goes bankrupt.").arg(amount, playerName(from));
                } else {
                    kind = QStringLiteral("transfer");
                    intro = (first.rent ? tr("%1 cannot pay the full rent of %2.").arg(playerName(from), owed)
                                        : tr("%1 cannot pay the full %2.").arg(playerName(from), owed))
                        + QLatin1Char(' ') + tr("%1 gets %2, all %3 has, and %3 goes bankrupt.").arg(playerName(to), amount, playerName(from));
                }
            } else if (payerHere && !payeeHere) {
                kind = QStringLiteral("paid");
                if (first.forcedTicket) {
                    title = tr("Ticket");
                    intro = tr("%1 sells you a ticket at %2, so you must pay %3.").arg(playerName(to), first.cause, amount);
                } else if (first.actor == from || first.actor == NoPlayer || first.actor == to)
                    // The amount before the name: "Dator 3 500 kr" reads as 3 500 kr.
                    intro = tr("You pay %1 to %2.").arg(amount, playerName(to));
                else if (first.byCard)
                    intro = tr("%1 drew a card, so you must pay %2.").arg(playerName(first.actor), amount);
                else
                    intro = tr("%1 landed on %2, so you must pay %3.").arg(playerName(first.actor), first.cause, amount);
            } else if (payeeHere && !payerHere) {
                kind = QStringLiteral("received");
                intro = tr("%1 pays you %2.").arg(playerName(from), amount);
            } else {
                kind = QStringLiteral("transfer");
                intro = tr("%1 pays %2 to %3.").arg(playerName(from), amount, playerName(to));
            }
        } else if (kind == QLatin1StringView("pays")) {
            kind = QStringLiteral("paid");
        } else if (kind == QLatin1StringView("gets")) {
            kind = QStringLiteral("received");
        }
        const auto is = [&kind](const char *k) { return kind == QLatin1StringView(k); };
        if (!intro.isEmpty()) {
            // Told above.
        } else if (is("received")) {
            title = you ? tr("Payment to you") : tr("Payment to %1").arg(name);
            intro = you ? tr("You receive %1.").arg(amount) : tr("%1 receives %2.").arg(name, amount);
        } else if (is("paid")) {
            title = tr("Payment");
            if (first.actor == who || first.actor == NoPlayer)
                intro = you ? tr("You must pay %1.").arg(amount) : tr("%1 must pay %2.").arg(name, amount);
            else if (first.byCard)
                intro = you ? tr("%1 drew a card, so you must pay %2.").arg(playerName(first.actor), amount)
                            : tr("%1 drew a card, so %2 must pay %3.").arg(playerName(first.actor), name, amount);
            else
                intro = you ? tr("%1 landed on %2, so you must pay %3.").arg(playerName(first.actor), first.cause, amount)
                            : tr("%1 landed on %2, so %3 must pay %4.").arg(playerName(first.actor), first.cause, name, amount);
        } else if (is("gained")) {
            intro = you ? tr("You get:") : tr("%1 gets:").arg(name);
        } else if (is("returned")) {
            intro = you ? tr("You give back to the bank:") : tr("%1 gives back to the bank:").arg(name);
        } else if (is("lost")) {
            intro = you ? tr("You lose:") : tr("%1 loses:").arg(name);
        } else if (is("bought")) {
            title = tr("Purchase");
            intro = tr("%1 buys:").arg(name);
        } else if (is("built")) {
            title = tr("Building");
            intro = tr("%1 builds:").arg(name);
        } else if (is("auction")) {
            // The result, and what the person here bid.
            title = tr("Auction");
            intro = items.first();
            lines = {QVariantMap{{QStringLiteral("text"), first.amount > 0 ? tr("Your bid") : tr("You passed")},
                                 {QStringLiteral("amount"), first.amount}}};
        } else {
            // "prison": the sentences themselves.
            intro = items.takeFirst();
            lines.removeFirst();
        }
        if (is("paid") && you && inDebt(who)) {
            DebtCause &d = m_debtCauses[who];
            if (d.cause.isEmpty()) {
                d.cause = first.cause;
                d.intro = intro;
            }
            d.lines << lines;
        } else {
            const Player *after_ = midway ? nullptr : after.findPlayer(who);
            emit noticeDue(who, kind, you, title, first.cause, intro, lines, total,
                           after_ ? static_cast<double>(after_->cash) : -1.0);
        }
    }
}

QString GameController::soundFor(const QJsonObject &ev) const
{
    const QString type = ev.value(QStringLiteral("type")).toString();
    const auto is = [&type](const char *t) { return type == QLatin1StringView(t); };
    if (is("turnStarted"))
        return clientFor(ev.value(QStringLiteral("player")).toInt(NoPlayer)) ? QStringLiteral("turn") : QString();
    if (is("propertyBought") || is("stockBought") || is("bondBought") || is("groupBought") || is("ticketBought"))
        return QStringLiteral("buy");
    if (is("built"))
        return QStringLiteral("build");
    if (is("mortgaged") || is("redeemed") || is("soldToBank") || is("deposited") || is("withdrew"))
        return QStringLiteral("deal");
    // Money from one player to another (rent, entrance, a ticket, ...).
    if (is("cashTransferred"))
        return ev.value(QStringLiteral("to")).toInt(NoPlayer) != NoPlayer && ev.value(QStringLiteral("amount")).toDouble() > 0
                   ? QStringLiteral("pay")
                   : QString();
    if (is("cardDrawn"))
        return QStringLiteral("card");
    if (is("imprisoned"))
        return QStringLiteral("prison");
    if (is("prisonAvoided"))
        return QStringLiteral("free");
    if (is("auctionWon") || (is("bondWon") && !ev.value(QStringLiteral("inPrison")).toBool()) || is("freeBondWon")
        || is("cardSold"))
        return QStringLiteral("prize");
    if (is("bankrupt"))
        return QStringLiteral("bankrupt");
    if (is("gameOver"))
        return QStringLiteral("fanfare");
    return {};
}

void GameController::reportBankDeal(const QJsonObject &ev)
{
    const QString type = ev.value(QStringLiteral("type")).toString();
    const int player = ev.value(QStringLiteral("player")).toInt(NoPlayer);
    const auto value = [&ev](const char *key) { return ev.value(QLatin1StringView(key)).toDouble(); };
    const int sq = ev.value(QStringLiteral("square")).toInt();
    const QString stock = ev.value(QStringLiteral("stock")).toString();
    const QString bond = ev.value(QStringLiteral("bond")).toString();
    if (type == QLatin1StringView("propertyBought"))
        emit bankDeal(player, tr("Bought %1").arg(squareName(sq)), -value("price"), QStringLiteral("plot:%1").arg(sq));
    else if (type == QLatin1StringView("stockBought"))
        emit bankDeal(player, tr("Bought a share: %1").arg(stockName(stock)), -value("price"), QStringLiteral("stock:") + stock);
    else if (type == QLatin1StringView("bondBought"))
        emit bankDeal(player, tr("Bought %1").arg(bondName(bond)), -value("price"), QStringLiteral("bond:") + bond);
    else if (type == QLatin1StringView("purchaseUndone")) {
        const QString kind = ev.value(QStringLiteral("kind")).toString();
        emit purchaseUndone(player,
                            kind + QLatin1Char(':')
                                + (kind == QLatin1StringView("plot") ? QString::number(sq)
                                   : kind == QLatin1StringView("stock") ? stock : bond),
                            value("price"));
    } else if (type == QLatin1StringView("mortgaged"))
        emit bankDeal(player, tr("Loan on %1").arg(squareLabel(sq)), value("amount"), {});
    else if (type == QLatin1StringView("redeemed"))
        emit bankDeal(player, tr("Repaid the loan on %1").arg(squareLabel(sq)), -value("amount"), {});
    else if (type == QLatin1StringView("soldToBank"))
        emit bankDeal(player, tr("Sold %1").arg(stock.isEmpty() ? squareName(sq) : stockName(stock)), value("amount"), {});
    else if (type == QLatin1StringView("deposited"))
        emit bankDeal(player, tr("Deposited in the bank"), -value("amount"), {});
    else if (type == QLatin1StringView("withdrew"))
        emit bankDeal(player, value("interest") > 0 ? tr("Withdrew, with %1 interest").arg(formatMoney(value("interest")))
                                                    : tr("Withdrew from the bank"),
                      value("amount") + value("interest"), {});
}

void GameController::appendLog(const QString &line, bool forStatus)
{
    m_log.prepend(line);
    while (m_log.size() > 200)
        m_log.removeLast();
    emit logChanged();
    if (forStatus)
        emit logAppended(line);
}

QString GameController::playerName(int id) const
{
    if (id == NoPlayer)
        return tr("the bank");
    const Player *p = m_state.findPlayer(id);
    return p ? p->name : tr("Player %1").arg(id + 1);
}

QString GameController::reasonText(const QString &reason) const
{
    if (reason == QLatin1StringView("rent"))
        return tr("rent");
    if (reason == QLatin1StringView("dividend"))
        return tr("dividend");
    if (reason == QLatin1StringView("levy"))
        return tr("cash call");
    if (reason == QLatin1StringView("card"))
        return tr("card");
    if (reason == QLatin1StringView("gratuity"))
        return tr("gratuity");
    if (reason == QLatin1StringView("interest"))
        return tr("interest");
    if (reason == QLatin1StringView("bondPrize"))
        return tr("bond prize");
    if (reason == QLatin1StringView("ticket"))
        return tr("ticket");
    if (reason == QLatin1StringView("entrance"))
        return tr("entrance");
    if (reason == QLatin1StringView("inheritanceTax"))
        return tr("inheritance tax");
    if (reason == QLatin1StringView("propertyTax"))
        return tr("property tax");
    if (reason == QLatin1StringView("repairs"))
        return tr("repairs");
    if (reason == QLatin1StringView("stockLosses"))
        return tr("share losses");
    if (reason == QLatin1StringView("freeBond"))
        return tr("free bond");
    if (reason == QLatin1StringView("bill"))
        return tr("bill");
    if (reason == QLatin1StringView("bail"))
        return tr("bail");
    return reason;
}

QString GameController::describeCommand(const QJsonObject &cmd) const
{
    const QString type = cmd.value(QStringLiteral("command")).toString();
    const QJsonObject args = cmd.value(QStringLiteral("args")).toObject();
    const int square = args.value(QStringLiteral("square")).toInt();
    const auto money = [&args](const char *key) {
        return finans::formatMoney(static_cast<Money>(args.value(QLatin1StringView(key)).toInteger()));
    };
    const auto sale = [&] {
        return args.contains(QStringLiteral("stock")) ? stockName(args.value(QStringLiteral("stock")).toString())
                                                      : squareName(square);
    };
    QString what;
    if (type == QLatin1StringView("rollDice"))
        what = tr("roll the dice");
    else if (type == QLatin1StringView("buyProperty"))
        what = tr("buy %1").arg(squareName(square > 0 ? square : m_state.pendingSquare));
    else if (type == QLatin1StringView("declineProperty"))
        what = tr("not buy %1").arg(squareName(m_state.pendingSquare));
    else if (type == QLatin1StringView("endTurn"))
        what = tr("end the turn");
    else if (type == QLatin1StringView("buyStock"))
        what = tr("buy a share: %1").arg(stockName(args.value(QStringLiteral("stock")).toString()));
    else if (type == QLatin1StringView("build"))
        what = tr("build on %1").arg(squareName(square));
    else if (type == QLatin1StringView("deposit"))
        what = tr("deposit %1").arg(money("amount"));
    else if (type == QLatin1StringView("withdraw"))
        what = tr("withdraw %1").arg(money("amount"));
    else if (type == QLatin1StringView("mortgage"))
        what = tr("mortgage %1").arg(squareLabel(square));
    else if (type == QLatin1StringView("redeem"))
        what = tr("redeem %1").arg(squareLabel(square));
    else if (type == QLatin1StringView("sellToBank"))
        what = tr("sell %1 to the bank").arg(sale());
    else if (type == QLatin1StringView("buyBond"))
        what = tr("buy %1").arg(bondName(args.value(QStringLiteral("bond")).toString()));
    else if (type == QLatin1StringView("placeBid"))
        what = args.value(QStringLiteral("amount")).toInteger() > 0 ? tr("bid %1").arg(money("amount")) : tr("pass");
    else if (type == QLatin1StringView("bidForPermit"))
        what = tr("offer %1 for site permit %2").arg(money("price"), args.value(QStringLiteral("permit")).toString());
    else if (type == QLatin1StringView("auctionCard"))
        what = tr("auction the card %1").arg(cardTitle(args.value(QStringLiteral("card")).toString()));
    else if (type == QLatin1StringView("choose")) {
        // The choice waiting, in the words a person would see it in.
        const QString option = args.value(QStringLiteral("option")).toString();
        QString label = option;
        QString title;
        if (m_state.phase == Phase::AwaitChoice && !m_state.choices.isEmpty()) {
            const QVariantMap texts = choiceTexts(m_state.choices.first());
            title = texts.value(QStringLiteral("title")).toString();
            for (const QVariant &v : texts.value(QStringLiteral("options")).toList()) {
                const QVariantMap o = v.toMap();
                if (o.value(QStringLiteral("id")).toString() == option)
                    label = o.value(QStringLiteral("label")).toString();
            }
        }
        what = title.isEmpty() ? tr("choose \"%1\"").arg(label) : tr("%1: \"%2\"").arg(title, label);
    } else
        what = type;
    return tr("%1: %2").arg(playerName(cmd.value(QStringLiteral("player")).toInt(NoPlayer)), what);
}

// What a payment was for, told to the player who paid (or, `received`,
// was paid) without naming them: "Rent to Bertil for Strandvägen".
QString GameController::paymentItem(const QJsonObject &ev, bool received) const
{
    const QString reason = ev.value(QStringLiteral("reason")).toString();
    const auto is = [&reason](const char *r) { return reason == QLatin1StringView(r); };
    const int sq = ev.value(QStringLiteral("square")).toInt();
    const bool transfer = ev.value(QStringLiteral("type")).toString() == QLatin1StringView("cashTransferred");
    const PlayerId toId = transfer ? ev.value(QStringLiteral("to")).toInt(NoPlayer) : NoPlayer;
    const QString to = playerName(toId);
    const QString from = playerName(transfer ? ev.value(QStringLiteral("from")).toInt(NoPlayer)
                                             : ev.value(QStringLiteral("player")).toInt(NoPlayer));
    if (received && !transfer) {
        // From the bank.
        if (is("dividend"))
            return tr("Dividend on the shares, from the bank");
        if (is("interest"))
            return tr("Interest on the deposit, from the bank");
        if (is("bill"))
            return tr("A bill from the bank");
        if (is("bail"))
            return tr("The bail back, for a double");
        if (is("bondPrize"))
            return tr("The prize for the free bond");
        return tr("From the bank");
    }
    if (received) {
        if (is("rent"))
            return tr("Rent from %1 for %2 (%3)").arg(from, squareName(sq), rentBasis(sq));
        if (is("ticket"))
            return tr("A ticket bought by %1 at %2").arg(from, squareName(sq));
        if (is("dividend"))
            return tr("Dividend from %1").arg(from);
        if (is("freeBond"))
            return tr("From %1, for the bond").arg(from);
        return tr("From %1").arg(from);
    }
    if (is("rent"))
        return tr("Rent to %1 for %2 (%3)").arg(to, squareName(sq), rentBasis(sq));
    if (is("ticket") && toId != NoPlayer)
        return tr("A ticket at %1, sold by %2").arg(squareName(sq), to);
    if (is("entrance"))
        return tr("Entrance at %1; the money stays on the square").arg(squareName(sq));
    if (is("bill"))
        return tr("The bank's bill from Börstips, due on square %1 once square 60 has been passed").arg(sq);
    if (is("levy"))
        return tr("Cash call on the shares held, to the bank (square %1)").arg(sq);
    if (is("inheritanceTax"))
        return tr("Inheritance tax on %1").arg(squareName(sq));
    if (is("propertyTax"))
        return tr("Property tax to the bank");
    if (is("repairs"))
        return tr("Repairs to the buildings, to the bank");
    if (is("stockLosses"))
        return tr("Losses on the shares, to the bank");
    if (is("freeBond"))
        return tr("To %1, who holds the bond").arg(to);
    if (is("dividend"))
        return tr("Dividend to %1").arg(to);
    if (transfer && toId != NoPlayer)
        return tr("To %1").arg(to);
    return tr("To the bank");
}

QString GameController::chargeDetail(const QString &reason, int player) const
{
    const Card *card = m_finanstidningen.find(m_causeCard);
    if (!card)
        card = m_borstips.find(m_causeCard);
    if (!card)
        return {};
    const QJsonObject &e = card->effect;
    const QString type = e.value(QStringLiteral("type")).toString();
    const auto line = [this](const QString &what, int count, Money each) {
        return tr("%1: %2 × %3").arg(what).arg(count).arg(formatMoney(each));
    };
    QStringList out;
    if ((reason == QLatin1StringView("repairs") && type == QLatin1StringView("repairs"))
        || (reason == QLatin1StringView("propertyTax") && type == QLatin1StringView("propertyTax"))) {
        // As GameEngine::buildingCharge: every building the player owns.
        QMap<QString, int> count;
        for (auto it = m_state.buildings.cbegin(); it != m_state.buildings.cend(); ++it) {
            if (it.value() <= 0 || m_state.ownerOf(it.key()) != player)
                continue;
            if (const Deed *d = deedAt(it.key()); d && !d->building.isEmpty())
                ++count[d->building];
        }
        const struct { const char *building, *rate; QString name; } kinds[] = {
            {"house", "perHouse", tr("Houses")}, {"shop", "perShop", tr("Shops")}, {"factory", "perFactory", tr("Factories")}};
        for (const auto &k : kinds) {
            const int n = count.value(QString::fromLatin1(k.building));
            const Money each = e.value(QLatin1StringView(k.rate)).toInteger();
            if (n > 0 && each > 0)
                out << line(k.name, n, each);
        }
    } else if (reason == QLatin1StringView("stockLosses") && type == QLatin1StringView("payPerStock")) {
        // As the engine's payPerStock: by the shares' percentages, in the
        // purse the player pays from (the director's, in a cartel).
        const bool member = m_state.cartel.has(player) && m_state.cartel.director != player;
        const Player *p = m_state.findPlayer(member ? m_state.cartel.director : player);
        const QJsonObject byPercent = e.value(QStringLiteral("byPercent")).toObject();
        const bool exceptFree = e.value(QStringLiteral("exceptFree")).toBool();
        QMap<int, int> count;
        for (const QString &id : p ? p->stocks : QStringList{}) {
            const StockType *st = m_securities.stock(id);
            if (st && !(st->free && exceptFree) && byPercent.value(QString::number(st->percent)).toInteger() > 0)
                ++count[st->percent];
        }
        for (auto it = count.cbegin(); it != count.cend(); ++it)
            out << line(tr("%1 % shares").arg(it.key()), it.value(), byPercent.value(QString::number(it.key())).toInteger());
    }
    return out.join(QLatin1Char('\n'));
}

// Which of the deed's two rents a plot's is: with its building or without.
QString GameController::rentBasis(int square) const
{
    const Deed *d = deedAt(square);
    if (m_state.buildings.value(square, 0) > 0)
        return buildingPhrase(d ? d->building : QString(), BuildingPhrase::With);
    return tr("no building");
}

// A payment, with why it is made: the square or the card behind it.
QString GameController::paymentText(const QJsonObject &ev) const
{
    const QString reason = ev.value(QStringLiteral("reason")).toString();
    const auto is = [&reason](const char *r) { return reason == QLatin1StringView(r); };
    const int sq = ev.value(QStringLiteral("square")).toInt();
    const QString deck = ev.value(QStringLiteral("deck")).toString() == QLatin1StringView("borstips")
        ? tr("Börstips") : tr("Finanstidningen");
    const bool byCard = ev.contains(QStringLiteral("deck"));

    if (ev.value(QStringLiteral("type")).toString() == QLatin1StringView("cashTransferred")) {
        const PlayerId toId = ev.value(QStringLiteral("to")).toInt(NoPlayer);
        const QString from = playerName(ev.value(QStringLiteral("from")).toInt());
        const QString to = playerName(toId);
        const QString amount = formatMoney(ev.value(QStringLiteral("amount")).toInteger());
        if (is("rent"))
            return tr("%1 paid %2 in rent to %3 for %4.").arg(from, amount, to, squareName(sq));
        // Entrance money goes on the square, not to the bank (rule g).
        if (is("entrance"))
            return tr("%1 paid %2 entrance at %3; it waits on the square.").arg(from, amount, squareName(sq));
        if (is("ticket"))
            return toId == NoPlayer ? tr("%1 paid %2 to the bank for a ticket at %3.").arg(from, amount, squareName(sq))
                                    : tr("%1 paid %2 to %3 for a ticket at %4.").arg(from, amount, to, squareName(sq));
        if (is("bill"))
            return tr("%1 repaid the bank's bill of %2 on square %3. The bill came from Börstips and falls due there once square 60 has been passed.")
                .arg(from, amount).arg(sq);
        if (is("levy"))
            return tr("%1 paid %2 to the bank on square %3: a cash call on the shares held.").arg(from, amount).arg(sq);
        if (is("inheritanceTax"))
            return tr("%1 paid %2 in inheritance tax on %3.").arg(from, amount, squareName(sq));
        if (is("propertyTax"))
            return tr("%1 paid %2 in property tax to the bank (card from %3).").arg(from, amount, deck);
        if (is("repairs"))
            return tr("%1 paid %2 to the bank for repairs to their buildings (card from %3).").arg(from, amount, deck);
        if (is("stockLosses"))
            return tr("%1 paid %2 to the bank for losses on their shares (card from %3).").arg(from, amount, deck);
        if (is("freeBond"))
            return tr("%1 paid %2 to %3, who holds the bond (card from %4).").arg(from, amount, to, deck);
        if (is("dividend"))
            return tr("%1 paid %2 in dividends to %3.").arg(from, amount, to);
        if (is("bail"))
            return tr("%1 paid %2 in bail to the bank instead of going to prison.").arg(from, amount);
        if (byCard)
            return tr("%1 paid %2 to %3 (card from %4).").arg(from, amount, to, deck);
        return tr("%1 paid %2 to %3 (%4).").arg(from, amount, to, reasonText(reason));
    }

    const QString who = playerName(ev.value(QStringLiteral("player")).toInt(NoPlayer));
    const Money delta = ev.value(QStringLiteral("delta")).toInteger();
    const QString amount = formatMoney(delta < 0 ? -delta : delta);
    if (delta < 0) {
        if (byCard)
            return tr("%1 paid %2 to the bank (card from %3).").arg(who, amount, deck);
        return tr("%1 paid %2 (%3).").arg(who, amount, reasonText(reason));
    }
    if (is("gratuity"))
        return tr("%1 received a gratuity of %2 for entering the bank.").arg(who, amount);
    if (is("interest"))
        return tr("%1 received %2 in interest on their deposit.").arg(who, amount);
    if (is("dividend"))
        return tr("%1 received %2 in dividends from the bank.").arg(who, amount);
    if (is("bondPrize"))
        return tr("%1 received a bond prize of %2.").arg(who, amount);
    if (is("bill"))
        return tr("%1 received a bill of %2 from the bank (card from %3), to repay at square 50 once square 60 has been passed.")
            .arg(who, amount, deck);
    if (is("bail"))
        return tr("%1 threw a double and got the bail of %2 back.").arg(who, amount);
    if (byCard)
        return tr("%1 received %2 from the bank (card from %3).").arg(who, amount, deck);
    return tr("%1 received %2 (%3).").arg(who, amount, reasonText(reason));
}

QString GameController::describeEvent(const QJsonObject &ev) const
{
    const QString type = ev.value(QStringLiteral("type")).toString();
    const QString who = playerName(ev.value(QStringLiteral("player")).toInt(NoPlayer));
    const int sq = ev.value(QStringLiteral("square")).toInt();
    const auto money = [&ev](const char *key) { return finans::formatMoney(static_cast<Money>(ev.value(QLatin1StringView(key)).toInteger())); };

    if (type == QLatin1StringView("gameStarted")) {
        QStringList names;
        for (const QJsonValue &v : ev.value(QStringLiteral("order")).toArray())
            names << playerName(v.toInt());
        return names.isEmpty() ? tr("The game has started.")
                               : tr("The game has started. Order of play, drawn by lot: %1.").arg(names.join(QStringLiteral(", ")));
    }
    if (type == QLatin1StringView("turnStarted"))
        return tr("%1's turn.").arg(who);
    if (type == QLatin1StringView("diceRolled")) {
        QStringList d;
        for (const QJsonValue &v : ev.value(QStringLiteral("dice")).toArray())
            d << QString::number(v.toInt());
        return tr("%1 rolled %2.").arg(who, d.join(QStringLiteral(" + ")));
    }
    if (type == QLatin1StringView("moved"))
        return tr("%1 moved to %2.").arg(who, squareLabel(ev.value(QStringLiteral("to")).toInt()));
    if (type == QLatin1StringView("lapCompleted"))
        return tr("%1 completed lap %2.").arg(who).arg(ev.value(QStringLiteral("laps")).toInt());
    if (type == QLatin1StringView("buyOffered"))
        return tr("%1 may buy %2 for %3.").arg(who, squareName(sq), money("price"));
    if (type == QLatin1StringView("propertyBought"))
        return tr("%1 bought %2 for %3.").arg(who, squareName(sq), money("price"));
    if (type == QLatin1StringView("stockBought"))
        return tr("%1 bought a share: %2.").arg(who, stockName(ev.value(QStringLiteral("stock")).toString()));
    if (type == QLatin1StringView("built")) {
        const QString b = ev.value(QStringLiteral("building")).toString();
        const QString name = squareName(sq);
        const QString price = money("price");
        if (b == QLatin1StringView("shop"))
            return tr("%1 built a shop on %2 for %3.").arg(who, name, price);
        if (b == QLatin1StringView("factory"))
            return tr("%1 built a factory on %2 for %3.").arg(who, name, price);
        return tr("%1 built a house on %2 for %3.").arg(who, name, price);
    }
    if (type == QLatin1StringView("rentDue")) {
        const int discount = ev.value(QStringLiteral("discountPercent")).toInt();
        if (discount <= 0)
            return {};
        return tr("%1 owns shares in %2 and gets %3 % off the rent.").arg(who, squareName(sq)).arg(discount);
    }
    if (type == QLatin1StringView("soldToBank")) {
        if (ev.contains(QStringLiteral("stock")))
            return tr("%1 sold %2 to the bank for %3.").arg(who, stockName(ev.value(QStringLiteral("stock")).toString()), money("amount"));
        return tr("%1 sold %2 to the bank for %3.").arg(who, squareName(sq), money("amount"));
    }
    if (type == QLatin1StringView("deposited"))
        return tr("%1 deposited %2 in the bank.").arg(who, money("amount"));
    if (type == QLatin1StringView("withdrew")) {
        if (ev.value(QStringLiteral("interest")).toInteger() > 0)
            return tr("%1 withdrew %2 from the bank, with %3 interest.").arg(who, money("amount"), money("interest"));
        return tr("%1 withdrew %2 from the bank.").arg(who, money("amount"));
    }
    if (type == QLatin1StringView("gratuity")) {
        QStringList d;
        for (const QJsonValue &v : ev.value(QStringLiteral("dice")).toArray())
            d << QString::number(v.toInt());
        return tr("%1 enters the bank and throws %2 for the gratuity.").arg(who, d.join(QStringLiteral(" + ")));
    }
    if (type == QLatin1StringView("mortgaged"))
        return tr("%1 mortgaged %2 for %3.").arg(who, squareLabel(sq), money("amount"));
    if (type == QLatin1StringView("inDebt"))
        return tr("%1 is %2 short and has to take loans or sell to the bank.").arg(who, money("short"));
    if (type == QLatin1StringView("debtSettled"))
        return tr("%1 has raised the money.").arg(who);
    if (type == QLatin1StringView("redeemed"))
        return tr("%1 redeemed %2 for %3.").arg(who, squareLabel(sq), money("amount"));
    if (type == QLatin1StringView("noRentMortgaged"))
        return tr("%1 is mortgaged: no rent.").arg(squareLabel(sq));
    if (type == QLatin1StringView("bondBought"))
        return tr("%1 bought %2.").arg(who, bondName(ev.value(QStringLiteral("bond")).toString()));
    if (type == QLatin1StringView("purchaseUndone")) {
        const QString kind = ev.value(QStringLiteral("kind")).toString();
        const QString what = kind == QLatin1StringView("plot")    ? squareName(sq)
                           : kind == QLatin1StringView("stock") ? stockName(ev.value(QStringLiteral("stock")).toString())
                                                                  : bondName(ev.value(QStringLiteral("bond")).toString());
        return tr("%1 undid buying %2 and got %3 back.").arg(who, what, money("price"));
    }
    if (type == QLatin1StringView("bondDraw")) {
        QStringList n;
        for (const QJsonValue &v : ev.value(QStringLiteral("numbers")).toArray())
            n << QString::number(v.toInt());
        const bool great = ev.value(QStringLiteral("kind")).toString() == QLatin1StringView("great");
        return great ? tr("The great bond draw: numbers %1 win.").arg(n.join(QStringLiteral(", ")))
                     : tr("The small bond draw: numbers %1 win.").arg(n.join(QStringLiteral(", ")));
    }
    if (type == QLatin1StringView("bondWon")) {
        if (ev.value(QStringLiteral("inPrison")).toBool())
            return tr("%1 holds the winning bond no. %3 but is in prison: no %2 from the bank, and the bond is kept.")
                .arg(who, money("prize"))
                .arg(ev.value(QStringLiteral("number")).toInt());
        return tr("%1 wins %2 with bond no. %3.").arg(who, money("prize")).arg(ev.value(QStringLiteral("number")).toInt());
    }
    if (type == QLatin1StringView("auctionStarted")) {
        QStringList numbers;
        for (const QJsonValue &v : ev.value(QStringLiteral("bonds")).toArray()) {
            if (const BondType *b = m_securities.bond(v.toString()))
                numbers << QString::number(b->number);
        }
        return tr("The bank auctions a bond; the winner picks one of numbers %1. Everyone bids, at least %2.")
            .arg(numbers.join(QStringLiteral(", ")), money("minimum"));
    }
    if (type == QLatin1StringView("bidPlaced"))
        return ev.value(QStringLiteral("pass")).toBool() ? tr("%1 passes.").arg(who) : tr("%1 has bid.").arg(who);
    if (type == QLatin1StringView("auctionWon"))
        return tr("%1 buys %2 for %3.").arg(who, bondName(ev.value(QStringLiteral("bond")).toString()), money("amount"));
    if (type == QLatin1StringView("permitSold"))
        return tr("%1 buys site permit %2 from %3 for %4.")
            .arg(who, ev.value(QStringLiteral("permit")).toString(), playerName(ev.value(QStringLiteral("seller")).toInt()), money("price"));
    if (type == QLatin1StringView("permitRefused"))
        return tr("%1 keeps site permit %2.").arg(who, ev.value(QStringLiteral("permit")).toString());
    if (type == QLatin1StringView("cardAuctionStarted"))
        return tr("%1 sells the card %2 to the highest bidder.").arg(who, cardTitle(ev.value(QStringLiteral("card")).toString()));
    if (type == QLatin1StringView("cardSold"))
        return tr("%1 buys %2 from %3 for %4.")
            .arg(who, cardTitle(ev.value(QStringLiteral("card")).toString()), playerName(ev.value(QStringLiteral("seller")).toInt()), money("amount"));
    if (type == QLatin1StringView("cardUnsold"))
        return tr("Nobody bid. %1 keeps the card.").arg(who);
    if (type == QLatin1StringView("auctionUnsold"))
        return tr("Nobody bid. The bond stays in the bank.");
    if (type == QLatin1StringView("auctionNoBonds"))
        return tr("The bank has no bonds left to auction.");
    if (type == QLatin1StringView("stockReturned"))
        return tr("%1 returns the free share to the bank.").arg(who);
    if (type == QLatin1StringView("propertyDeclined"))
        return tr("%1 declined to buy %2.").arg(who, squareName(sq));
    if (type == QLatin1StringView("cannotAfford"))
        return tr("%1 cannot afford %2.").arg(who, squareName(sq));
    if (type == QLatin1StringView("cashTransferred") || type == QLatin1StringView("cashChanged"))
        return paymentText(ev);
    if (type == QLatin1StringView("cardDrawn")) {
        const QString deck = ev.value(QStringLiteral("deck")).toString() == QLatin1StringView("borstips")
            ? tr("Börstips") : tr("Finanstidningen");
        return tr("%1 drew %2: %3").arg(who, deck, drawnCardText(ev, QStringLiteral("text")));
    }
    if (type == QLatin1StringView("cardSkipped")) {
        if (ev.value(QStringLiteral("reason")).toString() == QLatin1StringView("card"))
            return tr("%1 takes no Finanstidningen this time.").arg(who);
        return tr("%1 must complete a lap before taking cards.").arg(who);
    }
    if (type == QLatin1StringView("imprisoned"))
        return tr("%1 is in prison and misses %2 throws.").arg(who).arg(ev.value(QStringLiteral("turns")).toInt());
    if (type == QLatin1StringView("turnSkipped"))
        return tr("%1 misses a throw.").arg(who);
    if (type == QLatin1StringView("extraThrow"))
        return tr("%1 throws again.").arg(who);
    if (type == QLatin1StringView("permitGranted"))
        return tr("%1 received site permit %2.").arg(who, ev.value(QStringLiteral("permit")).toString());
    if (type == QLatin1StringView("stockReceived"))
        return tr("%1 received a share.").arg(who);
    if (type == QLatin1StringView("bondReceived"))
        return tr("%1 received a bond.").arg(who);
    if (type == QLatin1StringView("ruleNotImplemented")) {
        if (ev.contains(QStringLiteral("card")))
            return tr("(This card's effect is not implemented yet.)");
        return tr("(Square %1: rule not implemented yet.)").arg(sq);
    }
    if (type == QLatin1StringView("ticketBought"))
        return tr("%1 has a ticket from %2.").arg(who, squareName(sq));
    if (type == QLatin1StringView("ticketRefused"))
        return tr("%1 is not sold a ticket at %2.").arg(who, squareName(sq));
    if (type == QLatin1StringView("vehicleReturned"))
        return tr("%1 has reached the bank; the vehicle goes back.").arg(who);
    if (type == QLatin1StringView("noTickets"))
        return tr("Bad times: no tickets are sold.");
    if (type == QLatin1StringView("noVehicle"))
        return tr("No vehicle is free at %1.").arg(squareName(sq));
    if (type == QLatin1StringView("landed")) {
        // A traffic place whose vehicle the player already travels in: the
        // engine offers no ticket then, and says nothing (landOnTraffic).
        const Deed *deed = deedAt(sq);
        const int id = ev.value(QStringLiteral("player")).toInt(NoPlayer);
        const Player *p = m_state.findPlayer(id);
        const QString vehicle = m_eventVehicles.contains(id) ? m_eventVehicles.value(id) : p ? p->vehicle : QString();
        if (deed && deed->kind == QLatin1StringView("transport") && deed->ticket && deed->jumpTo == 0
            && !vehicle.isEmpty() && vehicle == deed->id)
            return tr("%1 already has a ticket from %2.").arg(who, squareName(sq));
        return {};
    }
    if (type == QLatin1StringView("choiceOffered")
        && ev.value(QStringLiteral("kind")).toString() == QLatin1StringView("sellTicket")) {
        const QJsonObject d = ev.value(QStringLiteral("data")).toObject();
        return tr("%1 decides whether %2 gets a ticket.")
            .arg(who, playerName(d.value(QStringLiteral("buyer")).toInt()));
    }
    if (type == QLatin1StringView("entranceCharged")) {
        // Rule g: with no owner everyone pays, and the money waits on the square.
        if (m_state.ownerOf(sq) == NoPlayer)
            return tr("Entrance at %1: nobody owns it, so everyone pays %2.").arg(squareName(sq), money("fee"));
        return tr("Entrance at %1: everyone but the owner pays %2.").arg(squareName(sq), money("fee"));
    }
    if (type == QLatin1StringView("poolCollected"))
        return tr("%1 collects %2 of entrance money at %3.").arg(who, money("amount"), squareName(sq));
    if (type == QLatin1StringView("inheritedLotReceived"))
        return tr("%1 inherits the plot.").arg(who);
    if (type == QLatin1StringView("inheritedLotPassed"))
        return tr("%1 hands the inherited plot to %2.").arg(who, playerName(ev.value(QStringLiteral("to")).toInt()));
    if (type == QLatin1StringView("prisonAfterBusiness")) {
        if (ev.value(QStringLiteral("immune")).toBool())
            return tr("%1 may do business first; a card in hand keeps them out of prison when the turn ends.").arg(who);
        return tr("%1 may do business before going to prison.").arg(who);
    }
    if (type == QLatin1StringView("prisonAvoided"))
        return tr("%1 shows the card and stays out of prison.").arg(who);
    if (type == QLatin1StringView("noBankIncome"))
        return tr("%1 is in prison and gets nothing from the bank.").arg(who);
    if (type == QLatin1StringView("headlineEnded"))
        return tr("“%1” no longer applies.").arg(cardTitle(ev.value(QStringLiteral("card")).toString()));
    if (type == QLatin1StringView("noDividends"))
        return tr("Bad times: %1 gets no dividend.").arg(who);
    if (type == QLatin1StringView("bankDayForAll"))
        return tr("Good times: square 60 applies to every player.");
    if (type == QLatin1StringView("freeSteps"))
        return tr("%1 moves %2 steps without throwing.").arg(who).arg(ev.value(QStringLiteral("steps")).toInt());
    if (type == QLatin1StringView("shareOfCashPaid"))
        return tr("%1 pays %2 to the bank.")
            .arg(who, formatMoney(static_cast<double>(ev.value(QStringLiteral("cash")).toInteger()
                                                      + ev.value(QStringLiteral("deposit")).toInteger())));
    if (type == QLatin1StringView("propertyTax"))
        return tr("%1 owes %2 in property tax.").arg(who, money("amount"));
    if (type == QLatin1StringView("cardDiscarded"))
        return ev.value(QStringLiteral("deck")).toString() == QLatin1StringView("borstips")
            ? tr("The top Börstips card goes to the bottom unread.")
            : tr("The top Finanstidningen card goes to the bottom unread.");
    if (type == QLatin1StringView("stocksForfeited"))
        return tr("%1's 30 % and 40 % shares go back to the bank without compensation.").arg(who);
    if (type == QLatin1StringView("buildingsLost"))
        return tr("%1 loses all their shops.").arg(who);
    if (type == QLatin1StringView("cardKept"))
        return tr("%1 keeps the card.").arg(who);
    if (type == QLatin1StringView("freeBondWon"))
        return tr("The free bond goes back to the bank.");
    if (type == QLatin1StringView("billGranted"))
        return tr("%1 is granted a bill of %2.").arg(who, money("amount"));
    if (type == QLatin1StringView("groupBought"))
        return tr("%1 buys Koncernen for %2. Squares 41–43 are sold to the bank first.").arg(who, money("price"));
    if (type == QLatin1StringView("groupDissolved"))
        return tr("Koncernen is dissolved.");
    if (type == QLatin1StringView("permitUsed"))
        return tr("%1 uses site permit %2; it goes back to the bank.").arg(who, ev.value(QStringLiteral("permit")).toString());
    if (type == QLatin1StringView("cartelProposed"))
        return tr("The other players may form a cartel against %1.").arg(playerName(ev.value(QStringLiteral("target")).toInt()));
    if (type == QLatin1StringView("cartelNotFormed"))
        return tr("Too few joined: no cartel.");
    if (type == QLatin1StringView("cartelFormed")) {
        QStringList names;
        for (const QJsonValue &v : ev.value(QStringLiteral("members")).toArray())
            names.append(playerName(v.toInt()));
        return tr("%1 form a cartel against %2. %3 is its director.")
            .arg(names.join(QStringLiteral(", ")), playerName(ev.value(QStringLiteral("target")).toInt()),
                 playerName(ev.value(QStringLiteral("director")).toInt()));
    }
    if (type == QLatin1StringView("cartelDissolved"))
        return tr("The cartel is dissolved: each member gets %1, and %2 collects the salary of %3.")
            .arg(money("share"), playerName(ev.value(QStringLiteral("director")).toInt()), money("salary"));
    if (type == QLatin1StringView("cartelBankrupt"))
        return tr("The cartel cannot pay: all its members leave the game.");
    if (type == QLatin1StringView("bankrupt"))
        return tr("%1 is bankrupt!").arg(who);
    if (type == QLatin1StringView("gameOver")) {
        const QString winner = playerName(ev.value(QStringLiteral("winner")).toInt());
        if (ev.value(QStringLiteral("reason")).toString() == QLatin1StringView("allShares"))
            return tr("Game over! %1 owns all the shares and wins.").arg(winner);
        return tr("Game over! %1 wins.").arg(winner);
    }
    return {};
}

// ---------------------------------------------------------------- state accessors

QString GameController::phase() const
{
    return toString(m_state.phase);
}

QVariantList GameController::lastDice() const
{
    QVariantList l;
    for (int d : m_state.lastDice)
        l.append(d);
    return l;
}

QVariantMap GameController::owners() const
{
    QVariantMap m;
    for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it)
        m.insert(QString::number(it.key()), it.value());
    return m;
}

QVariantMap GameController::buildings() const
{
    QVariantMap m;
    for (auto it = m_state.buildings.cbegin(); it != m_state.buildings.cend(); ++it) {
        if (it.value() > 0)
            m.insert(QString::number(it.key()), it.value());
    }
    return m;
}

QVariantMap GameController::mortgages() const
{
    QVariantMap m;
    for (auto it = m_state.mortgages.cbegin(); it != m_state.mortgages.cend(); ++it)
        m.insert(QString::number(it.key()), static_cast<double>(it.value()));
    return m;
}

QStringList GameController::undoable() const
{
    if (!localTurn())
        return {};
    QStringList keys;
    for (const BankPurchase &b : m_state.undoable)
        keys.append(b.kind + QLatin1Char(':') + (b.kind == QLatin1StringView("plot") ? QString::number(b.square) : b.id));
    return keys;
}

QVariantList GameController::purchases() const
{
    // Offers are for the current player; only show them at that player's computer.
    if (!localTurn())
        return {};
    const Player *p = m_state.currentPlayer();
    const Money cash = p ? p->cash : 0;
    QVariantList l;
    for (const Offer &o : m_state.purchases) {
        QVariantMap m{{QStringLiteral("kind"), o.kind},
                      {QStringLiteral("price"), static_cast<double>(o.price)},
                      {QStringLiteral("affordable"), cash >= o.price}};
        if (o.kind == QLatin1StringView("bond")) {
            m.insert(QStringLiteral("bond"), o.stock);
            m.insert(QStringLiteral("name"), bondName(o.stock));
        } else if (o.kind == QLatin1StringView("stock")) {
            const StockType *st = m_securities.stock(o.stock);
            m.insert(QStringLiteral("stock"), o.stock);
            m.insert(QStringLiteral("name"), stockName(o.stock));
            if (st)
                m.insert(QStringLiteral("detail"), tr("%1 % · dividend %2").arg(st->percent).arg(finans::formatMoney(st->dividend)));
        } else if (o.kind == QLatin1StringView("group")) {
            const Deed *g = m_deeds.ofKind(QStringLiteral("group"));
            m.insert(QStringLiteral("square"), o.square);
            m.insert(QStringLiteral("name"), deedName(g));
            m.insert(QStringLiteral("detail"), tr("Squares 41–43; their owners must sell them to the bank"));
        } else {
            m.insert(QStringLiteral("square"), o.square);
            m.insert(QStringLiteral("name"), squareName(o.square));
            const Deed *d = m_deeds.forSquare(o.square);
            if (d && d->rent && d->rent->plain && d->rent->built)
                m.insert(QStringLiteral("detail"), tr("Rent %1").arg(finans::formatMoney(*d->rent->plain)) + QStringLiteral(" · ")
                                                       + buildingPhrase(d->building, BuildingPhrase::Rent,
                                                                        finans::formatMoney(*d->rent->built)));
            else if (d && d->ticket && d->ticket->built)
                m.insert(QStringLiteral("detail"), tr("Ticket %1").arg(finans::formatMoney(*d->ticket->built)));
            else if (d && d->entrance && d->entrance->built)
                m.insert(QStringLiteral("detail"), tr("Entrance %1").arg(finans::formatMoney(*d->entrance->built)));
        }
        if (!o.permit.isEmpty()) {
            m.insert(QStringLiteral("detail"), tr("Uses site permit %1").arg(o.permit));
            m.insert(QStringLiteral("permit"), o.permit);
            m.insert(QStringLiteral("permitInUse"), p && p->permitsInUse.contains(o.permit));
        }
        l.append(m);
    }
    return l;
}

QVariantList GameController::builds() const
{
    if (!localTurn())
        return {};
    const Player *p = m_state.currentPlayer();
    const Money cash = p ? p->cash : 0;
    QVariantList l;
    for (const Offer &o : m_state.builds) {
        const Deed *d = deedAt(o.square);
        Money planTotal = 0;
        const QVariantList plan = planList(m_state.buildPlans.value(o.square), &planTotal);
        // Left out when neither the cash nor loans and sales would pay for it.
        if (cash < o.price && cash + planTotal < o.price)
            continue;
        l.append(QVariantMap{
            {QStringLiteral("square"), o.square},
            {QStringLiteral("label"), buildingPhrase(o.building, BuildingPhrase::On, squareName(o.square))},
            {QStringLiteral("price"), static_cast<double>(o.price)},
            {QStringLiteral("rent"), static_cast<double>(d && d->rent ? d->rent->built.value_or(0) : 0)},
            {QStringLiteral("permit"), o.permit},
            // Already used this turn: it covers this building too, unasked.
            {QStringLiteral("permitInUse"), p && !o.permit.isEmpty() && p->permitsInUse.contains(o.permit)},
            {QStringLiteral("affordable"), cash >= o.price},
            // Too little cash: the loans and sales that would pay for it.
            {QStringLiteral("plan"), plan},
            {QStringLiteral("covered"), cash < o.price && cash + planTotal >= o.price},
        });
    }
    return l;
}

// Whole phrases per building, as Swedish articles follow the noun's gender.
QString GameController::buildingPhrase(const QString &building, BuildingPhrase phrase, const QString &arg) const
{
    const bool shop = building == QLatin1StringView("shop");
    const bool factory = building == QLatin1StringView("factory");
    switch (phrase) {
    case BuildingPhrase::With:
        return shop ? tr("with a shop") : factory ? tr("with a factory") : tr("with a house");
    case BuildingPhrase::On:
        return shop ? tr("A shop on %1").arg(arg) : factory ? tr("A factory on %1").arg(arg) : tr("A house on %1").arg(arg);
    case BuildingPhrase::Rent:
        return shop ? tr("Rent with a shop: %1").arg(arg) : factory ? tr("Rent with a factory: %1").arg(arg)
                    : tr("Rent with a house: %1").arg(arg);
    }
    return {};
}

int GameController::bankPlayer() const
{
    if (!m_inGame)
        return NoPlayer;
    // A player here who has to raise money, in turn or not.
    if (const PlayerId debtor = localDebtor(); debtor != NoPlayer)
        return debtor;
    // A player here asked a choice that costs money: their own loans.
    if (m_state.phase == Phase::AwaitChoice && !m_state.choices.isEmpty()) {
        const PlayerId chooser = m_state.choices.first().player;
        const Player *p = m_state.findPlayer(chooser);
        if (p && !p->ai && clientFor(chooser))
            return chooser;
    }
    if (localTurn())
        return m_state.currentPlayerId();
    const PlayerId id = chatSender();
    const Player *p = m_state.findPlayer(id);
    return p && !p->ai && !p->bankrupt ? id : NoPlayer;
}

QVariantList GameController::turnOrder() const
{
    QVariantList l;
    for (int i = 0; i < static_cast<int>(m_state.players.size()); ++i)
        l.append(m_state.playerAt(i));
    return l;
}

PlayerId GameController::localDebtor() const
{
    for (const Debt &d : m_state.debts) {
        if (clientFor(d.player))
            return d.player;
    }
    return NoPlayer;
}

QVariantMap GameController::debt() const
{
    const PlayerId id = localDebtor();
    const Debt *d = m_state.debtOf(id);
    const Player *p = m_state.findPlayer(id);
    if (!d || !p)
        return {};
    Money total = 0;
    const QVariantList plan = planList(d->plan, &total);
    const Money owed = -p->cash;
    return {
        {QStringLiteral("player"), id},
        {QStringLiteral("name"), p->name},
        {QStringLiteral("owed"), static_cast<double>(owed)},
        // Told to the debtor, a person here: "You are 3 000 kr short (rent to
        // Anna)."; what the payment was for is left out when the payments
        // behind it are listed (cause, lines).
        {QStringLiteral("text"), m_debtCauses.value(id).lines.isEmpty()
                                     ? tr("You are %1 short (%2 to %3).").arg(formatMoney(owed), reasonText(d->reason), playerName(d->to))
                                     : tr("You are %1 short.").arg(formatMoney(owed))},
        {QStringLiteral("plan"), plan},
        {QStringLiteral("planTotal"), static_cast<double>(total)},
        // The payments behind it, as the notice dialog tells them.
        {QStringLiteral("cause"), m_debtCauses.value(id).cause},
        {QStringLiteral("intro"), m_debtCauses.value(id).intro},
        {QStringLiteral("lines"), m_debtCauses.value(id).lines},
    };
}

// The loans and sales the engine suggests, for the screen: {kind, text, price}.
QVariantList GameController::planList(const QList<Offer> &plan, Money *total) const
{
    QVariantList l;
    for (const Offer &o : plan) {
        QString text;
        if (o.kind == QLatin1StringView("mortgage"))
            text = tr("Loan on %1").arg(squareLabel(o.square));
        else if (o.kind == QLatin1StringView("sellStock"))
            text = tr("Sell %1").arg(stockName(o.stock));
        else
            text = tr("Sell %1").arg(squareName(o.square));
        l.append(QVariantMap{{QStringLiteral("kind"), o.kind},
                             {QStringLiteral("text"), text},
                             {QStringLiteral("price"), static_cast<double>(o.price)}});
        if (total)
            *total += o.price;
    }
    return l;
}

void GameController::settleDebt()
{
    const PlayerId id = localDebtor();
    if (id != NoPlayer)
        sendAs(id, CommandType::SettleDebt);
}

// The bank window's offers: the current player's, or out of turn the loans
// and sales open to the player at this computer.
QList<Offer> GameController::bankOffers(bool loans) const
{
    const PlayerId id = bankPlayer();
    if (id == NoPlayer)
        return {};
    if (id == m_state.currentPlayerId()) {
        if (m_state.debts.isEmpty())
            return localTurn() ? (loans ? m_state.loans : m_state.sales) : QList<Offer>();
        // In debt: loans and sales, no repaying.
        if (!loans)
            return m_state.sales;
        QList<Offer> l;
        for (const Offer &o : m_state.loans) {
            if (o.kind == QLatin1StringView("mortgage"))
                l.append(o);
        }
        return l;
    }
    QList<Offer> l;
    for (const Offer &o : m_state.bankDeals.value(id)) {
        if ((o.kind == QLatin1StringView("mortgage")) == loans)
            l.append(o);
    }
    return l;
}

QVariantList GameController::loans() const
{
    const Player *p = m_state.findPlayer(bankPlayer());
    const Money cash = p ? p->cash : 0;
    QVariantList l;
    for (const Offer &o : bankOffers(true)) {
        l.append(QVariantMap{
            {QStringLiteral("kind"), o.kind},
            {QStringLiteral("square"), o.square},
            {QStringLiteral("name"), squareName(o.square)},
            {QStringLiteral("income"), incomeText(o.square)},
            {QStringLiteral("price"), static_cast<double>(o.price)},
            {QStringLiteral("affordable"), o.kind == QLatin1StringView("mortgage") || cash >= o.price},
        });
    }
    return l;
}

QString GameController::incomeText(int square) const
{
    const Deed *d = m_deeds.forSquare(square);
    if (!d)
        return {};
    if (d->rent) {
        const bool built = m_state.buildings.value(square, 0) > 0;
        if (built && d->rent->built && !d->building.isEmpty())
            return buildingPhrase(d->building, BuildingPhrase::Rent, finans::formatMoney(*d->rent->built));
        if (d->rent->plain)
            return tr("Rent %1").arg(finans::formatMoney(*d->rent->plain));
    }
    if (d->ticket && d->ticket->built)
        return tr("Ticket %1").arg(finans::formatMoney(*d->ticket->built));
    if (d->entrance && d->entrance->built)
        return tr("Entrance %1").arg(finans::formatMoney(*d->entrance->built));
    return {};
}

QVariantList GameController::sales() const
{
    QVariantList l;
    for (const Offer &o : bankOffers(false)) {
        const bool stock = o.kind == QLatin1StringView("sellStock");
        // A share as in the Buy tab: its dividend rate and dividend.
        QString income;
        if (!stock)
            income = incomeText(o.square);
        else if (const StockType *st = m_securities.stock(o.stock))
            income = tr("%1 % · dividend %2").arg(st->percent).arg(finans::formatMoney(st->dividend));
        l.append(QVariantMap{
            {QStringLiteral("kind"), o.kind},
            {QStringLiteral("square"), o.square},
            {QStringLiteral("stock"), o.stock},
            {QStringLiteral("name"), stock ? stockName(o.stock) : squareName(o.square)},
            {QStringLiteral("income"), income},
            {QStringLiteral("price"), static_cast<double>(o.price)},
            {QStringLiteral("affordable"), true},
        });
    }
    return l;
}

QVariantMap GameController::choice() const
{
    if (m_state.phase != Phase::AwaitChoice || m_state.choices.isEmpty())
        return {};
    const Choice &c = m_state.choices.first();
    const Player *p = m_state.findPlayer(c.player);
    if (!p || p->ai || !clientFor(c.player))
        return {};
    return choiceTexts(c);
}

QVariantMap GameController::choiceTexts(const Choice &c) const
{
    const Player *p = m_state.findPlayer(c.player);
    if (!p)
        return {};
    const QJsonObject &d = c.data;
    const int square = d.value(QStringLiteral("square")).toInt();
    const QString price = finans::formatMoney(d.value(QStringLiteral("price")).toInteger());
    QString title;
    QString text;
    QVariantList options;
    bool grid = false; // short options in a grid, also when there are few
    // `square`: where the option takes the player, shown while pointing at it.
    auto option = [&options](const QString &id, const QString &label, int square = 0) {
        QVariantMap o{{QStringLiteral("id"), id}, {QStringLiteral("label"), label}};
        if (square > 0)
            o.insert(QStringLiteral("square"), square);
        options.append(o);
    };
    if (c.kind == QLatin1StringView("sellTicket")) {
        title = tr("Sell a ticket?");
        text = tr("%1 has stopped on %2. As the owner you decide whether %1 gets a ticket, for %3 to you.")
                   .arg(playerName(d.value(QStringLiteral("buyer")).toInt()), squareName(square), price);
        option(QStringLiteral("sell"), tr("Sell the ticket"));
        option(QStringLiteral("refuse"), tr("Don't sell"));
    } else if (c.kind == QLatin1StringView("buyTicket")) {
        const Deed *deed = deedAt(square);
        title = d.value(QStringLiteral("change")).toBool() ? tr("Change vehicle?") : tr("Buy a ticket?");
        text = deed ? deed->text.in(m_language) : QString();
        if (d.value(QStringLiteral("change")).toBool())
            text += QLatin1Char(' ') + tr("You pay the difference.");
        option(QStringLiteral("buy"), d.value(QStringLiteral("price")).toInteger() > 0 ? tr("Buy for %1").arg(price) : tr("Take it, free"));
        option(QStringLiteral("refuse"), tr("No thanks"));
    } else if (c.kind == QLatin1StringView("harbourStep")) {
        const int steps = d.value(QStringLiteral("steps")).toInt();
        const int step = d.value(QStringLiteral("step")).toInt(1);
        title = tr("By boat");
        text = tr("You threw %1. The boat goes one step further or one step shorter.").arg(steps);
        const QList<int> further = m_board.forwardPath(p->position, steps + step, true);
        const QList<int> shorter = m_board.forwardPath(p->position, steps - step, true);
        const int furtherTo = further.isEmpty() ? p->position : further.last();
        const int shorterTo = shorter.isEmpty() ? p->position : shorter.last();
        option(QStringLiteral("plus"), tr("One step further, to %1").arg(squareLabel(furtherTo)), furtherTo);
        option(QStringLiteral("minus"), tr("One step shorter, to %1").arg(squareLabel(shorterTo)), shorterTo);
    } else if (c.kind == QLatin1StringView("freeSteps")) {
        title = tr("Good times");
        text = tr("You travel by car or train: move 1–10 steps without throwing.");
        for (const QString &o : c.options) {
            const QList<int> path = m_board.forwardPath(p->position, o.toInt(), true);
            option(o, o, path.isEmpty() ? 0 : path.last());
        }
    } else if (c.kind == QLatin1StringView("cabinShortcut")) {
        title = tr("The Sports cabin");
        text = tr("Continue to square %1? You get no gratuity.").arg(square);
        option(QStringLiteral("go"), tr("Continue to %1").arg(square), square);
        option(QStringLiteral("stay"), tr("Stay"));
    } else if (c.kind == QLatin1StringView("moveDirection")) {
        const int steps = d.value(QStringLiteral("steps")).toInt();
        int forward = p->position;
        int back = p->position;
        for (int i = 0; i < steps; ++i) {
            forward = m_board.next(forward);
            back = m_board.previous(back);
        }
        title = tr("Move %1 steps").arg(steps);
        const bool mayStay = c.options.contains(QStringLiteral("stay"));
        text = mayStay ? tr("Forward or back, as you please.") : tr("Forward or back: you must move.");
        option(QStringLiteral("forward"), tr("Forward to %1").arg(squareLabel(forward)), forward);
        option(QStringLiteral("back"), tr("Back to %1").arg(squareLabel(back)), back);
        if (mayStay)
            option(QStringLiteral("stay"), tr("Stay"));
    } else if (c.kind == QLatin1StringView("ownPlot")) {
        title = tr("To one of your plots");
        text = tr("Which plot do you go to?");
        for (const QString &o : c.options)
            option(o, squareLabel(o.toInt()), o.toInt());
    } else if (c.kind == QLatin1StringView("bail")) {
        const QString bail = finans::formatMoney(d.value(QStringLiteral("bail")).toInteger());
        title = tr("Arrested");
        text = tr("Put up %1 bail and you need not go to prison. A double on your next throw brings the money back.").arg(bail);
        option(QStringLiteral("pay"), tr("Pay %1 bail").arg(bail));
        option(QStringLiteral("prison"), tr("Go to prison"));
    } else if (c.kind == QLatin1StringView("joinCartel")) {
        const QString target = playerName(d.value(QStringLiteral("target")).toInt());
        title = tr("Form a cartel against %1?").arg(target);
        text = tr("%1 owns the 100 000 kr share or the industrial plots 41–43. Members hand their cash, shares and "
                  "bonds to a director chosen by lot, who does all their business, and pay %2 towards the director's "
                  "salary. When the director has gone two laps, the cartel sells its securities and what it bought to "
                  "the bank and shares the cash equally. If it cannot pay its debts, all members leave the game.")
                   .arg(target, finans::formatMoney(d.value(QStringLiteral("salary")).toInteger()));
        option(QStringLiteral("join"), tr("Join the cartel"));
        option(QStringLiteral("stayOut"), tr("Stay out"));
    } else if (c.kind == QLatin1StringView("sellPermit")) {
        const QString buyer = playerName(d.value(QStringLiteral("buyer")).toInt());
        const QString permit = d.value(QStringLiteral("permit")).toString();
        title = tr("Sell site permit %1?").arg(permit);
        text = tr("%1 bids %2 for your site permit %3.").arg(buyer, price, permit);
        option(QStringLiteral("sell"), tr("Sell for %1").arg(price));
        option(QStringLiteral("refuse"), tr("Keep it"));
    } else if (c.kind == QLatin1StringView("drawBond") || c.kind == QLatin1StringView("buyBond")
               || c.kind == QLatin1StringView("pickBond")) {
        if (c.kind == QLatin1StringView("drawBond")) {
            const bool great = d.value(QStringLiteral("draw")).toString() == QLatin1StringView("great");
            title = great ? tr("The great bond draw") : tr("The small bond draw");
            text = tr("Before the bank throws the dice you may buy one bond, for %1. The sum of the dice wins the "
                      "top prize, the higher die the second and the lower die the third. Which number?").arg(price);
        } else if (c.kind == QLatin1StringView("buyBond")) {
            title = tr("Good times on square 60");
            text = tr("Every player may buy a bond, for %1. In the draws the sum of the dice wins the top prize, "
                      "the higher die the second and the lower die the third. Which number?").arg(price);
        } else {
            title = tr("You won the bond auction");
            text = tr("You paid %1. In the draws the sum of the dice wins the top prize, the higher die the second "
                      "and the lower die the third. Which bond do you take?")
                       .arg(finans::formatMoney(d.value(QStringLiteral("amount")).toInteger()));
        }
        // Bonds in a grid, however few: the numbers alone.
        grid = true;
        for (const QString &o : c.options) {
            if (const BondType *b = m_securities.bond(o))
                option(o, QString::number(b->number));
        }
        if (c.options.contains(QStringLiteral("skip")))
            option(QStringLiteral("skip"), c.kind == QLatin1StringView("drawBond") ? tr("No bond") : tr("No thanks"));
    }
    // Options that cost more than the chooser has (a cartel member's money
    // is the director's), and what loans and sales would cover them.
    const Player *payer = p;
    if (m_state.cartel.has(p->id) && m_state.cartel.director != p->id) {
        if (const Player *d = m_state.findPlayer(m_state.cartel.director))
            payer = d;
    }
    Money cost = 0;
    for (QVariant &v : options) {
        QVariantMap o = v.toMap();
        const Money optionCost = c.cost(o.value(QStringLiteral("id")).toString());
        o.insert(QStringLiteral("short"), payer->cash < optionCost);
        v = o;
        cost = qMax(cost, optionCost);
    }
    Money planTotal = 0;
    const QVariantList plan = planList(c.plan, &planTotal);
    return {
        {QStringLiteral("kind"), c.kind},
        {QStringLiteral("player"), c.player},
        {QStringLiteral("title"), title},
        {QStringLiteral("text"), text},
        {QStringLiteral("options"), options},
        {QStringLiteral("grid"), grid},
        {QStringLiteral("cash"), static_cast<double>(payer->cash)},
        {QStringLiteral("cost"), static_cast<double>(cost)},
        // "You have 2 000 kr; 1 000 kr more is needed."
        {QStringLiteral("shortText"), payer->cash < cost
                                          ? tr("You have %1; %2 more is needed.").arg(formatMoney(payer->cash), formatMoney(cost - payer->cash))
                                          : QString()},
        {QStringLiteral("plan"), plan},
        {QStringLiteral("covered"), payer->cash < cost && payer->cash + planTotal >= cost},
    };
}

QVariantMap GameController::headline() const
{
    const Card *c = m_state.headline.isEmpty() ? nullptr : m_finanstidningen.find(m_state.headline);
    if (!c)
        return {};
    return {{QStringLiteral("title"), c->title.in(m_language)}, {QStringLiteral("text"), c->text.in(m_language)}};
}

QVariantMap GameController::pools() const
{
    QVariantMap m;
    for (auto it = m_state.pools.cbegin(); it != m_state.pools.cend(); ++it) {
        if (it.value() > 0)
            m.insert(QString::number(it.key()), static_cast<double>(it.value()));
    }
    return m;
}

const Deed *GameController::deedAt(int square) const
{
    if (m_state.groupOwner != NoPlayer) {
        if (const Deed *g = m_deeds.ofKind(QStringLiteral("group")); g && g->squares.contains(square))
            return g;
    }
    return m_deeds.forSquare(square);
}

QString GameController::deedName(const Deed *deed) const
{
    if (!deed)
        return {};
    return deed->name.in(m_language);
}

QString GameController::cardTitle(const QString &id) const
{
    if (const Card *c = m_finanstidningen.find(id))
        return c->title.in(m_language);
    if (const Card *c = m_borstips.find(id)) {
        // Börstips cards have no titles: the start of the text will do.
        const QString text = c->text.in(m_language);
        return text.section(QLatin1Char('.'), 0, 0);
    }
    return id;
}

QStringList GameController::squareRules(int number) const
{
    if (number < 1 || number > m_board.size())
        return {};
    const Rules rules;
    const Square &s = m_board.square(number);
    const auto money = [this](Money m) { return formatMoney(static_cast<double>(m)); };
    QStringList out;
    switch (s.type) {
    case SquareType::Blank:
        break;
    case SquareType::Start:
        out << tr("Every time you pass square 60 you stop here, whatever the dice show, and take a Börstips card (rule x). Being sent back here from square 11 gives no card.");
        break;
    case SquareType::Prison:
        out << tr("Stopping here costs you your next %1 throws. While in prison you may receive money from the other players, but not from the bank (rule i).").arg(s.skipTurns);
        break;
    case SquareType::GoToPrison:
        out << tr("You go to prison on square %1, but first you may do your business: buy, build, borrow (rule i).")
                   .arg(m_board.firstOfType(SquareType::Prison));
        break;
    case SquareType::Finanstidningen:
        out << tr("Take the top Finanstidningen card. Its headline applies to all players; some headlines stay face up until the next card is taken (rule d).");
        if (s.thenMoveTo > 0)
            out << tr("Then go on to square %1.").arg(s.thenMoveTo);
        break;
    case SquareType::Borstips:
        out << tr("Take the top Börstips card. It applies only to you, and goes to the bottom of the pile once you have followed it (rule e).");
        break;
    case SquareType::ExtraThrow:
        out << tr("Throw the dice again and move on from here.");
        break;
    case SquareType::MoveTo:
        out << (s.direction == MoveDirection::Back
                    ? tr("Go back to square %1 and do what it says.").arg(s.target)
                    : tr("Go straight on to square %1 and do what it says.").arg(s.target));
        break;
    case SquareType::InheritedLot:
        out << tr("The plot goes free to the first player to stop here. It may be built on whenever the owner is about to throw (rule j).");
        if (const Deed *d = deedAt(number); d && d->inheritanceTax > 0)
            out << tr("When the owner stops here they pay %1 in inheritance tax; anyone else pays rent.").arg(money(d->inheritanceTax));
        break;
    case SquareType::Property:
        break;
    case SquareType::Permit:
        out << tr("Site permit %1 goes free to the first player to stop here (rule h).").arg(s.permit);
        break;
    case SquareType::DepositCheck:
        out << tr("If you have at least %1 deposited in the bank, go straight on to square %2.").arg(money(s.threshold)).arg(s.target);
        break;
    case SquareType::StockDividendAll:
        out << tr("The bank pays you the dividend on all your shares. While “Bad times” is face up the bank pays no dividends.");
        break;
    case SquareType::StockLevy:
        out << tr("If you hold 30 % or 40 % shares, pay the bank %1 % of their face value.").arg(s.percent);
        break;
    case SquareType::BondAuction:
        out << tr("The bank sells its lowest-numbered bond to the highest bidder. Every player bids once, unseen; a bid must be at least the bond's face value.");
        break;
    case SquareType::PayDividendToOthers:
        if (s.stockPercent > 0)
            out << tr("Pay each of the other players the dividend on their %1 % shares.").arg(s.stockPercent);
        else
            out << tr("Pay each of the other players %1 % of the face value of all their shares.").arg(s.percent);
        break;
    case SquareType::FreeStock:
        if (const StockType *st = m_securities.freeStock())
            out << tr("You get the free share, worth %1 with a dividend of %2, if no other player holds it. It goes back to the bank once the bank has paid a dividend on it, and does not count towards winning.")
                       .arg(money(st->face), money(st->dividend));
        break;
    case SquareType::FreeBond:
        if (const BondType *bt = m_securities.freeBond())
            out << tr("You get the free bond, number %1, if no other player holds it.").arg(bt->number);
        break;
    case SquareType::SmallBondDraw: {
        QStringList prizes;
        for (Money m : rules.smallDrawPrizes)
            prizes << money(m);
        out << tr("You may buy one bond, and then the small bond draw is held: the prizes are %1 (rule t).").arg(QLocale().createSeparatedList(prizes));
        out << tr("The sum of the dice wins the top prize, the higher die the second and the lower die the third. A bond that wins goes back to the bank.");
        break;
    }
    case SquareType::BankDay:
        out << tr("You get %1 % interest on your deposit and the dividend on your shares, and may buy one bond (rule p). While “Good times” is face up this applies to every player.")
                   .arg(rules.interestPercent);
        break;
    }

    // Plots and enterprises, by their deed.
    if (s.type == SquareType::Property) {
        const Deed *d = deedAt(number);
        const QString kind = d ? d->kind : QString();
        if (kind == QLatin1StringView("transport"))
            out << tr("When you stop here, the owner decides whether you buy a ticket; with it you move further, as the deed says. A vehicle goes back to its square when it reaches square %1 (rule f).")
                       .arg(rules.bankEntrySquare);
        else if (kind == QLatin1StringView("amusement"))
            out << tr("When someone stops here, every player who does not own it pays entrance. The money waits on the square until the owner stops here (rule g).");
        else if (kind == QLatin1StringView("cabin"))
            out << tr("The first player to stop here may buy it (rule k).");
        if (kind != QLatin1StringView("cabin"))
            out << tr("It is bought from the bank while you stand on square 30 or 44–60, before you throw (rule a).");
        if (s.kind == PropertyKind::Residential || s.kind == PropertyKind::Commercial || s.kind == PropertyKind::Industrial)
            out << tr("The owner may build when they pass or stop on it, in any order (rule a).");
        if (s.kind == PropertyKind::Industrial)
            out << tr("A player with the %1 share and an industrial plot may buy the Group deed; then the owners of squares 41–43 must sell them to the bank (rule v).").arg(money(100000));
    }

    // Rule a, b and o: the bank squares.
    if (rules.isBuySquare(number)) {
        out << tr("Before you throw here you may buy any unowned plot, traffic place, amusement place or share, and deposit or withdraw money (rules a and b).");
        if (number == rules.bankEntrySquare)
            out << tr("Passing into the bank here gives a gratuity: an extra throw, %1 per pip (rule o).").arg(money(rules.gratuityPerPip));
    }
    return out;
}

QVariantList GameController::deckCards(const QString &deck) const
{
    const Deck &d = deck == QLatin1StringView("borstips") ? m_borstips : m_finanstidningen;
    QVariantList out;
    for (const Card &c : d.cards()) {
        if (c.placeholder)
            continue;
        out.append(QVariantMap{
            {QStringLiteral("title"), c.title.in(m_language)},
            {QStringLiteral("text"), c.text.in(m_language)},
        });
    }
    return out;
}

QString GameController::drawnCardText(const QJsonObject &ev, const QString &field) const
{
    // The card in the client's own data, in the language chosen; a card it
    // does not know, as the server told it (Swedish or English).
    const QString id = ev.value(QStringLiteral("card")).toString();
    const Card *c = m_finanstidningen.find(id);
    if (!c)
        c = m_borstips.find(id);
    if (c)
        return (field == QLatin1StringView("title") ? c->title : c->text).in(m_language);
    const QString lang = m_language == QLatin1StringView("sv") ? QStringLiteral("Sv") : QStringLiteral("En");
    return ev.value(field + lang).toString();
}

QVariantList GameController::languageList() const
{
    QVariantList out;
    for (const Language &l : languages())
        out.append(QVariantMap{{QStringLiteral("code"), l.code}, {QStringLiteral("name"), l.name}});
    return out;
}

int GameController::localBidder() const
{
    if (m_state.phase != Phase::AwaitBids)
        return -1;
    for (PlayerId id : m_state.auctionBidders) {
        const Player *p = m_state.findPlayer(id);
        if (p && !p->ai && clientFor(id))
            return id;
    }
    return -1;
}

QString GameController::auctionBondNumbers() const
{
    QStringList numbers;
    for (const QString &id : m_state.auctionBonds) {
        if (const BondType *b = m_securities.bond(id))
            numbers << QString::number(b->number);
    }
    return numbers.join(QStringLiteral(", "));
}

QString GameController::bondName(const QString &id) const
{
    const BondType *b = m_securities.bond(id);
    if (!b)
        return id;
    return b->free ? tr("Free bond no. %1").arg(b->number) : tr("Bond no. %1").arg(b->number);
}

QString GameController::stockName(const QString &id) const
{
    const StockType *st = m_securities.stock(id);
    if (!st)
        return id;
    if (st->free)
        return tr("Free share in %1").arg(st->companyName.in(m_language));
    return tr("%1, %2").arg(st->companyName.in(m_language), finans::formatMoney(st->face));
}

int GameController::diceCount() const
{
    return 2; // TODO: send rules with the state
}

// ---------------------------------------------------------------- board data

QString GameController::squareName(int number) const
{
    if (number < 1 || number > m_board.size())
        return {};
    const Square &s = m_board.square(number);
    const QString name = s.name.in(m_language);
    return name.isEmpty() ? tr("square %1").arg(number) : name;
}

// The name with the number, for mortgages and moves: "Järnverk (square 12)".
QString GameController::squareLabel(int number) const
{
    if (number < 1 || number > m_board.size())
        return {};
    const QString name = m_board.square(number).name.in(m_language);
    return name.isEmpty() ? tr("square %1").arg(number) : tr("%1 (square %2)").arg(name).arg(number);
}

QVariantMap GameController::square(int number) const
{
    if (number < 1 || number > m_board.size() || !m_layout.isValid())
        return {};
    const Square &s = m_board.square(number);
    const SquareGeometry &g = m_layout.square(number);
    QVariantList poly;
    for (const QPointF &p : g.polygon)
        poly.append(p);
    QVariantList sides; // [x1, y1, x2, y2] each
    for (const QLineF &l : g.sides)
        sides.append(QVariant(QVariantList{l.x1(), l.y1(), l.x2(), l.y2()}));
    QVariantList strip;
    for (const QPointF &p : g.strip)
        strip.append(p);
    const auto amount = [&](std::optional<DeedAmounts> Deed::*field, bool built) {
        const Deed *d = deedAt(number);
        if (!d || !(d->*field))
            return 0.0;
        return static_cast<double>((built ? (d->*field)->built : (d->*field)->plain).value_or(0));
    };
    return {
        {QStringLiteral("number"), s.number},
        {QStringLiteral("type"), toString(s.type)},
        {QStringLiteral("kind"), toString(s.kind)},
        // What can be built on the plot: house, shop, factory or nothing.
        {QStringLiteral("building"), deedAt(number) ? deedAt(number)->building : QString()},
        // The rent on the deed, without and with the building (0 if none).
        {QStringLiteral("rent"), static_cast<double>(deedAt(number) && deedAt(number)->rent
                                                     ? deedAt(number)->rent->plain.value_or(0) : 0)},
        {QStringLiteral("rentBuilt"), static_cast<double>(deedAt(number) && deedAt(number)->rent
                                                          ? deedAt(number)->rent->built.value_or(0) : 0)},
        // The rest of the deed, for the square's details (0 or empty where
        // the deed has none): what building costs, the bank loan and the
        // bank's buy-back without and with the building, the tickets and
        // entrance for a non-owner and the owner, the inheritance tax and
        // the deed's own text.
        {QStringLiteral("deed"), deedAt(number) != nullptr},
        {QStringLiteral("buildCost"), static_cast<double>(deedAt(number) ? deedAt(number)->buildCost : 0)},
        {QStringLiteral("mortgageable"), deedAt(number) && deedAt(number)->loan.has_value()},
        {QStringLiteral("loan"), amount(&Deed::loan, false)},
        {QStringLiteral("loanBuilt"), amount(&Deed::loan, true)},
        {QStringLiteral("buyBack"), amount(&Deed::buyBack, false)},
        {QStringLiteral("buyBackBuilt"), amount(&Deed::buyBack, true)},
        {QStringLiteral("ticket"), amount(&Deed::ticket, false)},
        {QStringLiteral("ticketOwned"), amount(&Deed::ticket, true)},
        {QStringLiteral("entrance"), amount(&Deed::entrance, false)},
        {QStringLiteral("entranceOwned"), amount(&Deed::entrance, true)},
        {QStringLiteral("inheritanceTax"), static_cast<double>(deedAt(number) ? deedAt(number)->inheritanceTax : 0)},
        {QStringLiteral("deedText"), deedAt(number) ? deedAt(number)->text.in(m_language) : QString()},
        {QStringLiteral("group"), s.group},
        {QStringLiteral("name"), s.name.in(m_language)},
        {QStringLiteral("note"), s.note.in(m_language)},
        {QStringLiteral("price"), static_cast<double>(s.price)},
        {QStringLiteral("verified"), s.verified},
        {QStringLiteral("polygon"), poly},
        {QStringLiteral("strip"), strip},
        {QStringLiteral("numberX"), g.numberCenter.x()},
        {QStringLiteral("numberY"), g.numberCenter.y()},
        {QStringLiteral("numberRotation"), g.numberRotation},
        {QStringLiteral("numberSize"), g.numberSize},
        {QStringLiteral("squash"), g.squash},
        {QStringLiteral("stripSide"), g.stripSide},
        {QStringLiteral("permit"), s.permit},
        {QStringLiteral("movesOn"), s.thenMoveTo > 0}, // e.g. take a card, then go to another square
        {QStringLiteral("forwardSide"), g.forwardSide},
        {QStringLiteral("picture"), g.picture.isEmpty() ? QString() : QStringLiteral("qrc:/finans/pictures/%1.svg").arg(g.picture)},
        {QStringLiteral("movesBack"), s.type == SquareType::MoveTo && s.direction == MoveDirection::Back},
        {QStringLiteral("arc"), g.arc},
        {QStringLiteral("sides"), sides},
        {QStringLiteral("x"), g.bounds.x()},
        {QStringLiteral("y"), g.bounds.y()},
        {QStringLiteral("width"), g.bounds.width()},
        {QStringLiteral("height"), g.bounds.height()},
        {QStringLiteral("labelX"), g.labelCenter.x()},
        {QStringLiteral("labelY"), g.labelCenter.y()},
        {QStringLiteral("labelWidth"), g.labelSize.width()},
        {QStringLiteral("labelHeight"), g.labelSize.height()},
        {QStringLiteral("labelRotation"), g.labelRotation},
        {QStringLiteral("anchorX"), g.anchor.x()},
        {QStringLiteral("anchorY"), g.anchor.y()},
    };
}

// Who holds a share or bond now: a player's name, or empty for the bank.
static QVariantMap holderOf(const GameState &state, const QString &id, bool bond)
{
    for (const Player &p : state.players) {
        if (bond ? p.bonds.contains(id) : p.stocks.contains(id))
            return {{QStringLiteral("holderId"), p.id}, {QStringLiteral("holder"), p.name}};
    }
    return {{QStringLiteral("holderId"), -1}, {QStringLiteral("holder"), QString()}};
}

QVariantMap GameController::shareInfo(const QString &companyOrStock) const
{
    QString company = companyOrStock;
    if (const StockType *st = m_securities.stock(companyOrStock))
        company = st->company;
    QVariantMap info;
    QVariantList certificates;
    for (const StockType &t : m_securities.stocks) {
        if (t.company != company)
            continue;
        if (certificates.isEmpty()) {
            QVariantList squares;
            for (int n : t.squares)
                squares.append(QVariantMap{{QStringLiteral("number"), n},
                                           {QStringLiteral("name"), m_board.square(n).name.in(m_language)}});
            info = {
                {QStringLiteral("company"), company},
                {QStringLiteral("name"), t.companyName.in(m_language)},
                {QStringLiteral("free"), t.free},
                {QStringLiteral("text"), t.text.in(m_language)},
                {QStringLiteral("squares"), squares},
                {QStringLiteral("discount"), Rules{}.shareDiscountPercent},
            };
        }
        QVariantMap c = holderOf(m_state, t.id, false);
        c.insert(QStringLiteral("id"), t.id);
        c.insert(QStringLiteral("face"), static_cast<double>(t.face));
        c.insert(QStringLiteral("percent"), t.percent);
        c.insert(QStringLiteral("dividend"), static_cast<double>(t.dividend));
        c.insert(QStringLiteral("buyBack"), t.buyBack ? static_cast<double>(*t.buyBack) : -1.0);
        certificates.append(c);
    }
    if (!info.isEmpty())
        info.insert(QStringLiteral("certificates"), certificates);
    return info;
}

QVariantMap GameController::bondInfo(const QString &bond) const
{
    const BondType *b = m_securities.bond(bond);
    if (!b)
        return {};
    QVariantMap info = holderOf(m_state, b->id, true);
    QVariantList prizes;
    for (Money m : Rules{}.smallDrawPrizes)
        prizes.append(static_cast<double>(m));
    info.insert(QStringLiteral("id"), b->id);
    info.insert(QStringLiteral("name"), bondName(b->id));
    info.insert(QStringLiteral("number"), b->number);
    info.insert(QStringLiteral("face"), static_cast<double>(b->face));
    info.insert(QStringLiteral("free"), b->free);
    info.insert(QStringLiteral("text"), b->text.in(m_language));
    info.insert(QStringLiteral("prizes"), prizes);
    return info;
}

int GameController::shareDiscount(int square, int playerId) const
{
    const Player *p = m_state.findPlayer(playerId);
    if (!p)
        return 0;
    // As the engine's purse(): a cartel member's shares are the director's.
    if (m_state.cartel.has(p->id) && m_state.cartel.director != p->id) {
        if (const Player *d = m_state.findPlayer(m_state.cartel.director))
            p = d;
    }
    int shares = 0;
    for (const QString &id : p->stocks) {
        const StockType *st = m_securities.stock(id);
        shares += st && st->squares.contains(square) ? 1 : 0;
    }
    return qMin(100, shares * Rules{}.shareDiscountPercent);
}

void GameController::setBoardStretch(qreal stretch)
{
    if (qFuzzyCompare(stretch, m_boardStretch))
        return;
    const BoardLayout layout = BoardLayout::load(QStringLiteral(":/finans/data/board_layout.json"), m_board.size(), nullptr, stretch);
    if (!layout.isValid())
        return;
    m_boardStretch = stretch;
    m_layout = layout;
    emit squaresChanged();
}

QVariantList GameController::squares() const
{
    QVariantList l;
    for (int n = 1; n <= m_board.size(); ++n)
        l.append(square(n));
    return l;
}

QString GameController::aiLevelName(const QString &level) const
{
    if (level == QLatin1StringView("easy"))
        return tr("Easy");
    if (level == QLatin1StringView("normal"))
        return tr("Normal");
    if (level == QLatin1StringView("hard"))
        return tr("Hard");
    if (level == QLatin1StringView("expert"))
        return tr("Expert");
    return level;
}

QVariantList GameController::aiLevels() const
{
    QVariantList out;
    for (const QString &id : ai::levelIds())
        out.append(QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("label"), aiLevelName(id)}});
    return out;
}

QString GameController::defaultAiLevel() const
{
    return ai::toString(ai::DefaultLevel);
}

QVariantList GameController::markers() const
{
    QVariantList l;
    for (const MarkerInfo &m : kMarkers) {
        l.append(QVariantMap{{QStringLiteral("id"), QString::fromLatin1(m.id)},
                             {QStringLiteral("label"), tr(m.labelEn)},
                             {QStringLiteral("color"), QColor(QString::fromLatin1(m.color))},
                             {QStringLiteral("source"), markerSource(QString::fromLatin1(m.id))}});
    }
    return l;
}

QString GameController::markerSource(const QString &marker) const
{
    return QStringLiteral("qrc:/finans/markers/%1/side.png").arg(marker);
}

QString GameController::markerTopSource(const QString &marker) const
{
    return QStringLiteral("qrc:/finans/markers/%1/top.png").arg(marker);
}

QString GameController::markerViewSource(const QString &marker, double heading) const
{
    // The nearest of the four directions the piece was pictured in.
    static const char *const views[] = {"e", "s", "w", "n"};
    const int quarter = ((qRound(heading / 90) % 4) + 4) % 4;
    return QStringLiteral("qrc:/finans/markers/%1/%2.png").arg(marker, QLatin1StringView(views[quarter]));
}

QString GameController::buildingSource(const QString &kind, double heading, bool top) const
{
    static const char *const views[] = {"e", "s", "w", "n"};
    const int quarter = ((qRound(heading / 90) % 4) + 4) % 4;
    return QStringLiteral("qrc:/finans/markers/buildings/%1_%2.png")
        .arg(kind, top ? QStringLiteral("top") : QString::fromLatin1(views[quarter]));
}

QColor GameController::markerColor(const QString &marker) const
{
    for (const MarkerInfo &m : kMarkers) {
        if (marker == QLatin1StringView(m.id))
            return QColor(QString::fromLatin1(m.color));
    }
    return Qt::gray;
}

QString GameController::formatMoney(double amount) const
{
    return finans::formatMoney(static_cast<Money>(amount));
}

