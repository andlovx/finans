#include "gamecontroller.h"

#include "core/money.h"
#include "core/protocol.h"

#include <QColor>
#include <QCoreApplication>
#include <QFile>
#include <QFont>
#include <QJsonArray>
#include <QLocale>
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
    {"car_blue", "#2747c9", QT_TRANSLATE_NOOP("GameController", "Blue car")},
    {"car_yellow", "#f3c228", QT_TRANSLATE_NOOP("GameController", "Yellow car")},
    {"train_clear", "#b9cbd6", QT_TRANSLATE_NOOP("GameController", "Clear train")},
    {"train_red", "#c81f3c", QT_TRANSLATE_NOOP("GameController", "Red train")},
    {"boat_teal", "#3b9f98", QT_TRANSLATE_NOOP("GameController", "Teal boat")},
    {"plane_orange", "#e2672b", QT_TRANSLATE_NOOP("GameController", "Orange airplane")},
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
    m_layout = BoardLayout::load(QStringLiteral(":/finans/data/board_layout.json"), m_board.size(), &error);
    if (!m_layout.isValid())
        qWarning("%s", qPrintable(error));

    m_language = QLocale::system().language() == QLocale::Swedish ? QStringLiteral("sv") : QStringLiteral("en");

    connect(&m_browser, &net::DiscoveryBrowser::serverFound, this, [this](const QJsonObject &info) {
        const QVariantMap entry = info.toVariantMap();
        for (const QVariant &v : std::as_const(m_discovered)) {
            const QVariantMap e = v.toMap();
            if (e.value(QStringLiteral("host")) == entry.value(QStringLiteral("host"))
                && e.value(QStringLiteral("port")) == entry.value(QStringLiteral("port")))
                return;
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

void GameController::setLanguage(const QString &language)
{
    if (language == m_language)
        return;
    m_language = language;
    applyLanguage();
    emit languageChanged();
    emit stateChanged();
}

void GameController::applyLanguage()
{
    QCoreApplication::removeTranslator(&m_translator);
    if (m_language == QLatin1StringView("sv")
        && m_translator.load(QStringLiteral(":/i18n/finans_sv.qm"))) {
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
        emit notify(e);
    });
    if (!isPrimary)
        return;
    connect(client, &net::GameClient::welcomed, this, &GameController::connectionChanged);
    connect(client, &net::GameClient::disconnected, this, [this] {
        setStatus(tr("Disconnected from server"));
        emit connectionChanged();
    });
    connect(client, &net::GameClient::lobbyReceived, this, &GameController::onLobby);
    connect(client, &net::GameClient::stateReceived, this, &GameController::onState);
    connect(client, &net::GameClient::eventReceived, this, &GameController::onEvent);
}

void GameController::startLocalGame(const QVariantList &seats, bool lan, int port)
{
    leaveGame();
    m_lan = lan;
    m_server = std::make_unique<server::GameServer>();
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
        return;
    }
    if (lan)
        m_server->enableDiscovery(protocol::DiscoveryPort);
    m_serverPort = m_server->port();

    for (const QVariant &v : seats) {
        const QVariantMap m = v.toMap();
        Pending p{m.value(QStringLiteral("name")).toString(), m.value(QStringLiteral("marker")).toString(),
                  m.value(QStringLiteral("ai")).toBool()};
        (p.ai ? m_pendingAi : m_pendingLocal).append(p);
    }
    m_autoStart = !lan;
    setStatus(tr("Starting local server..."));
    emit connectionChanged();
    connectNextLocal();
}

// Local players connect one after another so that the first one becomes host.
void GameController::connectNextLocal()
{
    const bool needSpectator = m_clients.empty() && m_pendingLocal.isEmpty();
    if (m_pendingLocal.isEmpty() && !needSpectator) {
        net::GameClient *host = primary();
        for (const Pending &p : std::as_const(m_pendingAi))
            host->addAi(p.name, p.marker);
        m_pendingAi.clear();
        if (m_autoStart)
            host->startGame();
        else
            setStatus(tr("Waiting for players on port %1").arg(m_serverPort));
        return;
    }

    const Pending next = needSpectator ? Pending{tr("Spectator"), {}, false} : m_pendingLocal.takeFirst();
    auto client = std::make_unique<net::GameClient>();
    net::GameClient *c = client.get();
    const bool isPrimary = m_clients.empty();
    m_clients.push_back(std::move(client));
    connectClient(c, isPrimary);
    connect(c, &net::GameClient::welcomed, this, [this, c, next, needSpectator] {
        if (needSpectator)
            connectNextLocal();
        else
            c->join(next.name, next.marker);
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
    connect(c, &net::GameClient::welcomed, this, [this, c, name, marker] {
        c->join(name, marker);
        setStatus(tr("Connected. Waiting for the host to start the game."));
    }, Qt::SingleShotConnection);
    setStatus(tr("Connecting to %1:%2...").arg(host).arg(port));
    c->connectToServer(host, static_cast<quint16>(port), name);
}

void GameController::addAiPlayer(const QString &name, const QString &marker)
{
    if (primary())
        primary()->addAi(name, marker);
}

void GameController::startGame()
{
    if (primary())
        primary()->startGame();
}

void GameController::leaveGame()
{
    m_clients.clear();
    m_server.reset();
    m_pendingLocal.clear();
    m_pendingAi.clear();
    m_lan = false;
    m_state = {};
    m_players.clear();
    m_lobbySeats.clear();
    m_log.clear();
    setInGame(false);
    emit lobbyChanged();
    emit playerCountChanged();
    emit stateChanged();
    emit logChanged();
    emit connectionChanged();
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
void GameController::build(int square) { sendFor(CommandType::Build, {{QStringLiteral("square"), square}}); }
void GameController::buyBond(const QString &bond) { sendFor(CommandType::BuyBond, {{QStringLiteral("bond"), bond}}); }
void GameController::deposit(double amount)
{
    sendFor(CommandType::Deposit, {{QStringLiteral("amount"), static_cast<qint64>(amount)}});
}
void GameController::withdraw(double amount)
{
    sendFor(CommandType::Withdraw, {{QStringLiteral("amount"), static_cast<qint64>(amount)}});
}
void GameController::mortgage(int square) { sendFor(CommandType::Mortgage, {{QStringLiteral("square"), square}}); }
void GameController::redeem(int square) { sendFor(CommandType::Redeem, {{QStringLiteral("square"), square}}); }
void GameController::sellPlot(int square) { sendFor(CommandType::SellToBank, {{QStringLiteral("square"), square}}); }
void GameController::sellStock(const QString &stock) { sendFor(CommandType::SellToBank, {{QStringLiteral("stock"), stock}}); }
void GameController::placeBid(int playerId, double amount)
{
    sendAs(playerId, CommandType::PlaceBid, {{QStringLiteral("amount"), static_cast<qint64>(amount)}});
}
void GameController::declineProperty() { sendFor(CommandType::DeclineProperty); }
void GameController::endTurn() { sendFor(CommandType::EndTurn); }

bool GameController::localTurn() const
{
    return m_inGame && clientFor(m_state.currentPlayerId()) != nullptr;
}

// ---------------------------------------------------------------- incoming

void GameController::onLobby(const QJsonObject &lobby)
{
    m_lobbySeats = lobby.value(QStringLiteral("seats")).toArray().toVariantList();
    emit lobbyChanged();
}

void GameController::onState(const QJsonObject &state)
{
    m_state = GameState::fromJson(state);
    const int oldCount = static_cast<int>(m_players.size());
    m_players.clear();
    for (const Player &p : m_state.players)
        m_players.append(player(p.id));
    if (oldCount != m_players.size())
        emit playerCountChanged();
    emit stateChanged();
    setInGame(m_state.phase != Phase::Lobby);
}

QVariantMap GameController::player(int id) const
{
    const Player *p = m_state.findPlayer(id);
    if (!p)
        return {};
    int owned = 0;
    for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it)
        owned += it.value() == id ? 1 : 0;
    return {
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
        {QStringLiteral("properties"), owned},
    };
}

QString GameController::rulesText() const
{
    const bool sv = m_language == QLatin1StringView("sv");
    QFile f(sv ? QStringLiteral(":/finans/rules/rules_sv.md") : QStringLiteral(":/finans/rules/rules_en.md"));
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
    }
    return doc.toHtml();
}

QVariantMap GameController::assets(int id) const
{
    const Player *p = m_state.findPlayer(id);
    if (!p)
        return {};
    const bool sv = m_language == QLatin1StringView("sv");

    QVariantList plots;
    Money plotValue = 0;
    Money loanTotal = 0;
    for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
        if (it.value() != id || it.key() < 1 || it.key() > m_board.size())
            continue;
        const Square &sq = m_board.square(it.key());
        const Deed *deed = m_deeds.forSquare(sq.number);
        const bool built = m_state.buildings.value(sq.number, 0) > 0 && deed;
        const Money value = sq.price + (built ? deed->buildCost : 0);
        const Money loan = m_state.mortgages.value(sq.number, 0);
        plotValue += value;
        loanTotal += loan;
        plots.append(QVariantMap{
            {QStringLiteral("number"), sq.number},
            {QStringLiteral("name"), sv ? sq.nameSv : sq.nameEn},
            {QStringLiteral("group"), sq.group},
            {QStringLiteral("price"), static_cast<double>(value)},
            {QStringLiteral("building"), built ? buildingPhrase(deed->building, BuildingPhrase::With) : QString()},
            {QStringLiteral("mortgaged"), loan > 0},
        });
    }

    // One row per company and face value, in the order of the securities
    // data; two certificates of the same value share a row.
    QVariantList stocks;
    Money stockValue = 0;
    for (const StockType &t : m_securities.stocks) {
        if (!p->stocks.contains(t.id))
            continue;
        stockValue += t.face;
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
            {QStringLiteral("number"), t.number},
            {QStringLiteral("face"), static_cast<double>(t.face)},
            {QStringLiteral("free"), t.free},
        });
    }

    return {
        {QStringLiteral("id"), p->id},
        {QStringLiteral("name"), p->name},
        {QStringLiteral("marker"), p->marker},
        {QStringLiteral("cash"), static_cast<double>(p->cash)},
        {QStringLiteral("deposit"), static_cast<double>(p->deposit)},
        {QStringLiteral("permits"), p->permits},
        {QStringLiteral("plots"), plots},
        {QStringLiteral("stocks"), stocks},
        {QStringLiteral("bonds"), bonds},
        {QStringLiteral("plotValue"), static_cast<double>(plotValue)},
        {QStringLiteral("stockValue"), static_cast<double>(stockValue)},
        {QStringLiteral("bondValue"), static_cast<double>(bondValue)},
        {QStringLiteral("loans"), static_cast<double>(loanTotal)},
        {QStringLiteral("total"), static_cast<double>(p->cash + p->deposit + plotValue + stockValue + bondValue - loanTotal)},
    };
}

void GameController::onEvent(const QJsonObject &ev)
{
    const QString type = ev.value(QStringLiteral("type")).toString();
    const int player = ev.value(QStringLiteral("player")).toInt(NoPlayer);
    if (type == QLatin1StringView("moved")) {
        emit playerMoved(player, toVariantList(ev.value(QStringLiteral("path")).toArray()),
                         ev.value(QStringLiteral("reason")).toString());
    } else if (type == QLatin1StringView("diceRolled")) {
        emit diceRolled(player, toVariantList(ev.value(QStringLiteral("dice")).toArray()));
    } else if (type == QLatin1StringView("cardDrawn")) {
        const bool sv = m_language == QLatin1StringView("sv");
        const QString deck = ev.value(QStringLiteral("deck")).toString();
        emit cardDrawn(player, deck,
                       ev.value(sv ? QStringLiteral("titleSv") : QStringLiteral("titleEn")).toString(),
                       ev.value(sv ? QStringLiteral("textSv") : QStringLiteral("textEn")).toString());
    }
    const QString line = describeEvent(ev);
    if (!line.isEmpty())
        appendLog(line);
}

void GameController::appendLog(const QString &line)
{
    m_log.prepend(line);
    while (m_log.size() > 200)
        m_log.removeLast();
    emit logChanged();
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
    return reason;
}

QString GameController::describeEvent(const QJsonObject &ev) const
{
    const QString type = ev.value(QStringLiteral("type")).toString();
    const QString who = playerName(ev.value(QStringLiteral("player")).toInt(NoPlayer));
    const int sq = ev.value(QStringLiteral("square")).toInt();
    const auto money = [&ev](const char *key) { return finans::formatMoney(static_cast<Money>(ev.value(QLatin1StringView(key)).toInteger())); };

    if (type == QLatin1StringView("gameStarted"))
        return tr("The game has started.");
    if (type == QLatin1StringView("turnStarted"))
        return tr("%1's turn.").arg(who);
    if (type == QLatin1StringView("diceRolled")) {
        QStringList d;
        for (const QJsonValue &v : ev.value(QStringLiteral("dice")).toArray())
            d << QString::number(v.toInt());
        return tr("%1 rolled %2.").arg(who, d.join(QStringLiteral(" + ")));
    }
    if (type == QLatin1StringView("moved"))
        return tr("%1 moved to %2.").arg(who, squareName(ev.value(QStringLiteral("to")).toInt()));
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
        return tr("%1 mortgaged %2 for %3.").arg(who, squareName(sq), money("amount"));
    if (type == QLatin1StringView("redeemed"))
        return tr("%1 redeemed %2 for %3.").arg(who, squareName(sq), money("amount"));
    if (type == QLatin1StringView("noRentMortgaged"))
        return tr("%1 is mortgaged: no rent.").arg(squareName(sq));
    if (type == QLatin1StringView("bondBought"))
        return tr("%1 bought %2.").arg(who, bondName(ev.value(QStringLiteral("bond")).toString()));
    if (type == QLatin1StringView("bondDraw")) {
        QStringList n;
        for (const QJsonValue &v : ev.value(QStringLiteral("numbers")).toArray())
            n << QString::number(v.toInt());
        const bool great = ev.value(QStringLiteral("kind")).toString() == QLatin1StringView("great");
        return great ? tr("The great bond draw: numbers %1 win.").arg(n.join(QStringLiteral(", ")))
                     : tr("The small bond draw: numbers %1 win.").arg(n.join(QStringLiteral(", ")));
    }
    if (type == QLatin1StringView("bondWon"))
        return tr("%1 wins %2 with bond no. %3.").arg(who, money("prize")).arg(ev.value(QStringLiteral("number")).toInt());
    if (type == QLatin1StringView("auctionStarted"))
        return tr("The bank auctions %1. Everyone bids, at least %2.")
            .arg(bondName(ev.value(QStringLiteral("bond")).toString()), money("minimum"));
    if (type == QLatin1StringView("bidPlaced"))
        return ev.value(QStringLiteral("pass")).toBool() ? tr("%1 passes.").arg(who) : tr("%1 has bid.").arg(who);
    if (type == QLatin1StringView("auctionWon"))
        return tr("%1 buys %2 for %3.").arg(who, bondName(ev.value(QStringLiteral("bond")).toString()), money("amount"));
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
    if (type == QLatin1StringView("cashTransferred"))
        return tr("%1 paid %2 to %3 (%4).")
            .arg(playerName(ev.value(QStringLiteral("from")).toInt()), money("amount"),
                 playerName(ev.value(QStringLiteral("to")).toInt()), reasonText(ev.value(QStringLiteral("reason")).toString()));
    if (type == QLatin1StringView("cashChanged")) {
        const Money delta = ev.value(QStringLiteral("delta")).toInteger();
        const QString reason = reasonText(ev.value(QStringLiteral("reason")).toString());
        return delta >= 0 ? tr("%1 received %2 (%3).").arg(who, formatMoney(delta), reason)
                          : tr("%1 paid %2 (%3).").arg(who, formatMoney(-delta), reason);
    }
    if (type == QLatin1StringView("cardDrawn")) {
        const bool sv = m_language == QLatin1StringView("sv");
        const QString deck = ev.value(QStringLiteral("deck")).toString() == QLatin1StringView("borstips")
            ? tr("Börstips") : tr("Finanstidningen");
        return tr("%1 drew %2: %3").arg(who, deck, ev.value(sv ? QStringLiteral("textSv") : QStringLiteral("textEn")).toString());
    }
    if (type == QLatin1StringView("cardSkipped"))
        return tr("%1 must complete a lap before taking cards.").arg(who);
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
        const Deed *d = m_deeds.forSquare(o.square);
        l.append(QVariantMap{
            {QStringLiteral("square"), o.square},
            {QStringLiteral("label"), buildingPhrase(o.building, BuildingPhrase::On, squareName(o.square))},
            {QStringLiteral("price"), static_cast<double>(o.price)},
            {QStringLiteral("rent"), static_cast<double>(d && d->rent ? d->rent->built.value_or(0) : 0)},
            {QStringLiteral("affordable"), cash >= o.price},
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

QVariantList GameController::loans() const
{
    if (!localTurn())
        return {};
    const Player *p = m_state.currentPlayer();
    const Money cash = p ? p->cash : 0;
    QVariantList l;
    for (const Offer &o : m_state.loans) {
        l.append(QVariantMap{
            {QStringLiteral("kind"), o.kind},
            {QStringLiteral("square"), o.square},
            {QStringLiteral("name"), squareName(o.square)},
            {QStringLiteral("price"), static_cast<double>(o.price)},
            {QStringLiteral("affordable"), o.kind == QLatin1StringView("mortgage") || cash >= o.price},
        });
    }
    return l;
}

QVariantList GameController::sales() const
{
    if (!localTurn())
        return {};
    QVariantList l;
    for (const Offer &o : m_state.sales) {
        const bool stock = o.kind == QLatin1StringView("sellStock");
        l.append(QVariantMap{
            {QStringLiteral("kind"), o.kind},
            {QStringLiteral("square"), o.square},
            {QStringLiteral("stock"), o.stock},
            {QStringLiteral("name"), stock ? stockName(o.stock) : squareName(o.square)},
            {QStringLiteral("price"), static_cast<double>(o.price)},
            {QStringLiteral("affordable"), true},
        });
    }
    return l;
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

int GameController::auctionBondNumber() const
{
    const BondType *b = m_securities.bond(m_state.auctionBond);
    return b ? b->number : 0;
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
        return tr("Free share in %1").arg(st->company);
    return tr("%1, %2").arg(st->company, finans::formatMoney(st->face));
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
    const QString name = m_language == QLatin1StringView("sv") ? s.nameSv : s.nameEn;
    return name.isEmpty() ? tr("square %1").arg(number) : name;
}

QVariantMap GameController::square(int number) const
{
    if (number < 1 || number > m_board.size() || !m_layout.isValid())
        return {};
    const Square &s = m_board.square(number);
    const SquareGeometry &g = m_layout.square(number);
    const bool sv = m_language == QLatin1StringView("sv");
    QVariantList poly;
    for (const QPointF &p : g.polygon)
        poly.append(p);
    return {
        {QStringLiteral("number"), s.number},
        {QStringLiteral("type"), toString(s.type)},
        {QStringLiteral("kind"), toString(s.kind)},
        {QStringLiteral("group"), s.group},
        {QStringLiteral("name"), sv ? s.nameSv : s.nameEn},
        {QStringLiteral("note"), sv ? s.noteSv : s.noteEn},
        {QStringLiteral("price"), static_cast<double>(s.price)},
        {QStringLiteral("verified"), s.verified},
        {QStringLiteral("polygon"), poly},
        {QStringLiteral("arc"), g.arc},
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

QVariantList GameController::squares() const
{
    QVariantList l;
    for (int n = 1; n <= m_board.size(); ++n)
        l.append(square(n));
    return l;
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
    return QStringLiteral("qrc:/finans/markers/%1.svg").arg(marker);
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

QVariantList GameController::banknotes(double amount) const
{
    QVariantList l;
    for (const auto &[note, count] : denominate(static_cast<Money>(amount)))
        l.append(QVariantMap{{QStringLiteral("value"), note}, {QStringLiteral("count"), count}});
    return l;
}
