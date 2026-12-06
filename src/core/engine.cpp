#include "core/engine.h"

#include <QJsonArray>

#include <algorithm>

namespace finans {

namespace {
QJsonArray toJsonArray(const QList<int> &l)
{
    QJsonArray a;
    for (int v : l)
        a.append(v);
    return a;
}
} // namespace

GameEngine::GameEngine(Board board, Deeds deeds, Deck finanstidningen, Deck borstips, Securities securities,
                       Rules rules, quint32 seed, QObject *parent)
    : QObject(parent)
    , m_board(std::move(board))
    , m_deeds(std::move(deeds))
    , m_finanstidningen(std::move(finanstidningen))
    , m_borstips(std::move(borstips))
    , m_securities(std::move(securities))
    , m_rules(rules)
    , m_rng(seed)
{
}

std::unique_ptr<GameEngine> GameEngine::createDefault(const Rules &rules, quint32 seed, QString *error)
{
    QString err;
    Board board = Board::loadDefault(&err);
    if (!board.isValid()) {
        if (error)
            *error = err;
        return nullptr;
    }
    Deeds deeds = Deeds::loadDefault(&err);
    Deck ft = Deck::loadDefault(DeckType::Finanstidningen, &err);
    Deck bt = Deck::loadDefault(DeckType::Borstips, &err);
    Securities sec = Securities::loadDefault(&err);
    return std::make_unique<GameEngine>(std::move(board), std::move(deeds), std::move(ft), std::move(bt),
                                        std::move(sec), rules, seed);
}

PlayerId GameEngine::addPlayer(const QString &name, const QString &marker, bool ai)
{
    if (m_state.phase != Phase::Lobby || static_cast<int>(m_state.players.size()) >= m_rules.maxPlayers)
        return NoPlayer;
    Player p;
    p.id = static_cast<PlayerId>(m_state.players.size());
    p.name = name;
    p.marker = marker;
    p.ai = ai;
    m_state.players.push_back(p);
    return p.id;
}

GameEngine::Result GameEngine::start()
{
    if (m_state.phase != Phase::Lobby)
        return Result::fail(QStringLiteral("Game already started"));
    if (static_cast<int>(m_state.players.size()) < m_rules.minPlayers)
        return Result::fail(QStringLiteral("Not enough players"));

    m_finanstidningen.shuffle(m_rng);
    m_borstips.shuffle(m_rng);
    for (Player &p : m_state.players) {
        p.cash = m_rules.startCash;
        p.position = 1;
    }
    m_state.currentIndex = 0;
    m_state.turn = 1;
    emitEvent(QStringLiteral("gameStarted"), {{QStringLiteral("rules"), m_rules.toJson()}});
    beginTurn(false);
    refreshOffers();
    emit stateChanged();
    return {};
}

Player &GameEngine::current()
{
    return m_state.players[static_cast<std::size_t>(m_state.currentIndex)];
}

void GameEngine::emitEvent(const QString &type, QJsonObject data)
{
    data.insert(QStringLiteral("type"), type);
    emit eventOccurred(data);
}

void GameEngine::setPhase(Phase phase)
{
    if (m_state.phase == Phase::GameOver)
        return;
    m_state.phase = phase;
}

void GameEngine::beginTurn(bool advance)
{
    const int n = static_cast<int>(m_state.players.size());
    if (advance) {
        m_state.currentIndex = (m_state.currentIndex + 1) % n;
        ++m_state.turn;
    }
    // Skip bankrupt players and players serving prison time.
    for (int guard = 0; guard < n * 8; ++guard) {
        Player &p = current();
        if (p.bankrupt) {
            m_state.currentIndex = (m_state.currentIndex + 1) % n;
            continue;
        }
        if (p.skipTurns > 0) {
            --p.skipTurns;
            emitEvent(QStringLiteral("turnSkipped"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("remaining"), p.skipTurns}});
            m_state.currentIndex = (m_state.currentIndex + 1) % n;
            continue;
        }
        break;
    }
    m_state.lastDice.clear();
    m_state.pendingSquare = 0;
    m_state.turnSquares.clear();
    setPhase(Phase::AwaitRoll);
    emitEvent(QStringLiteral("turnStarted"),
              {{QStringLiteral("player"), current().id}, {QStringLiteral("turn"), m_state.turn}});
}

QList<int> GameEngine::rollDice()
{
    if (m_diceProvider)
        return m_diceProvider(m_rules.diceCount);
    QList<int> dice;
    for (int i = 0; i < m_rules.diceCount; ++i)
        dice.append(static_cast<int>(m_rng.bounded(1, 7)));
    return dice;
}

GameEngine::Result GameEngine::apply(const Command &cmd)
{
    const QJsonObject json = cmd.toJson();
    emit commandReceived(json);
    Result r = applyCommand(cmd);
    if (!r.ok)
        emit commandRejected(json, r.error);
    return r;
}

GameEngine::Result GameEngine::applyCommand(const Command &cmd)
{
    if (m_state.phase == Phase::Lobby)
        return Result::fail(QStringLiteral("Game has not started"));
    if (m_state.phase == Phase::GameOver)
        return Result::fail(QStringLiteral("Game is over"));
    if (cmd.player != current().id)
        return Result::fail(QStringLiteral("Not your turn"));

    Player &p = current();
    switch (cmd.type) {
    case CommandType::RollDice: {
        if (m_state.phase != Phase::AwaitRoll)
            return Result::fail(QStringLiteral("You cannot roll now"));
        const QList<int> dice = rollDice();
        m_state.lastDice = dice;
        int steps = 0;
        for (int d : dice)
            steps += d;
        emitEvent(QStringLiteral("diceRolled"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("dice"), toJsonArray(dice)}});
        setPhase(Phase::AwaitEndTurn); // landing may override (buy offer, extra throw)
        movePlayer(p, m_board.forwardPath(p.position, steps, m_rules.stopAtStart), QStringLiteral("dice"));
        resolveLanding(p, 0);
        break;
    }
    case CommandType::BuyProperty: {
        const int requested = cmd.args.value(QStringLiteral("square")).toInt(0);
        if (m_state.phase == Phase::AwaitBuyDecision && (requested == 0 || requested == m_state.pendingSquare)) {
            // The Sports cabin, offered to the first player who lands on it.
            const Square &sq = m_board.square(m_state.pendingSquare);
            if (p.cash < sq.price)
                return Result::fail(QStringLiteral("Not enough cash"));
            p.cash -= sq.price;
            m_state.owners.insert(sq.number, p.id);
            emitEvent(QStringLiteral("propertyBought"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}, {QStringLiteral("price"), sq.price}});
            m_state.pendingSquare = 0;
            setPhase(Phase::AwaitEndTurn);
            break;
        }
        // Rule a: from the bank, on squares 44–60 or 30.
        const QList<Offer> offers = computePurchases(p);
        const auto it = std::find_if(offers.cbegin(), offers.cend(), [requested](const Offer &o) {
            return o.kind == QLatin1StringView("plot") && o.square == requested;
        });
        if (it == offers.cend())
            return Result::fail(QStringLiteral("You cannot buy that now"));
        if (p.cash < it->price)
            return Result::fail(QStringLiteral("Not enough cash"));
        p.cash -= it->price;
        m_state.owners.insert(requested, p.id);
        emitEvent(QStringLiteral("propertyBought"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), requested}, {QStringLiteral("price"), it->price}});
        break;
    }
    case CommandType::BuyStock: {
        const QString id = cmd.args.value(QStringLiteral("stock")).toString();
        const QList<Offer> offers = computePurchases(p);
        const auto it = std::find_if(offers.cbegin(), offers.cend(), [&id](const Offer &o) {
            return o.kind == QLatin1StringView("stock") && o.stock == id;
        });
        if (it == offers.cend())
            return Result::fail(QStringLiteral("You cannot buy that now"));
        if (p.cash < it->price)
            return Result::fail(QStringLiteral("Not enough cash"));
        p.cash -= it->price;
        p.stocks.append(id);
        emitEvent(QStringLiteral("stockBought"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("stock"), id}, {QStringLiteral("price"), it->price}});
        checkShareVictory(p);
        break;
    }
    case CommandType::Build: {
        const int square = cmd.args.value(QStringLiteral("square")).toInt(0);
        const QList<Offer> offers = computeBuilds(p);
        const auto it = std::find_if(offers.cbegin(), offers.cend(), [square](const Offer &o) { return o.square == square; });
        if (it == offers.cend())
            return Result::fail(QStringLiteral("You cannot build there now"));
        if (p.cash < it->price)
            return Result::fail(QStringLiteral("Not enough cash"));
        p.cash -= it->price;
        m_state.buildings.insert(square, 1);
        emitEvent(QStringLiteral("built"),
                  {{QStringLiteral("player"), p.id},
                   {QStringLiteral("square"), square},
                   {QStringLiteral("building"), it->building},
                   {QStringLiteral("price"), it->price}});
        break;
    }
    case CommandType::DeclineProperty: {
        if (m_state.phase != Phase::AwaitBuyDecision)
            return Result::fail(QStringLiteral("Nothing to decline"));
        emitEvent(QStringLiteral("propertyDeclined"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), m_state.pendingSquare}});
        m_state.pendingSquare = 0;
        setPhase(Phase::AwaitEndTurn);
        break;
    }
    case CommandType::EndTurn: {
        if (m_state.phase != Phase::AwaitEndTurn)
            return Result::fail(QStringLiteral("You cannot end your turn now"));
        beginTurn(true);
        break;
    }
    }
    refreshOffers();
    emit stateChanged();
    return {};
}

void GameEngine::movePlayer(Player &p, const QList<int> &path, const QString &reason)
{
    if (path.isEmpty())
        return;
    const int from = p.position;
    // A lap is completed when a forward walk arrives on square 1.
    if (reason != QLatin1StringView("jump") && path.contains(1) && path.last() == 1 && from != 1) {
        ++p.laps;
        emitEvent(QStringLiteral("lapCompleted"), {{QStringLiteral("player"), p.id}, {QStringLiteral("laps"), p.laps}});
    }
    p.position = path.last();
    // Squares passed or stopped on, for building (rule a). A jump only stops.
    if (p.id == m_state.currentPlayerId()) {
        if (reason == QLatin1StringView("jump"))
            m_state.turnSquares.append(path.last());
        else
            m_state.turnSquares.append(path);
    }
    emitEvent(QStringLiteral("moved"),
              {{QStringLiteral("player"), p.id},
               {QStringLiteral("from"), from},
               {QStringLiteral("to"), p.position},
               {QStringLiteral("path"), toJsonArray(path)},
               {QStringLiteral("reason"), reason}});
}

void GameEngine::moveTo(Player &p, int target, MoveDirection dir, const QString &reason, int depth)
{
    const QString r = dir == MoveDirection::Jump ? QStringLiteral("jump") : reason;
    movePlayer(p, m_board.pathTo(p.position, target, dir), r);
    resolveLanding(p, depth + 1);
}

void GameEngine::resolveLanding(Player &p, int depth)
{
    if (depth > m_rules.maxMoveChain || m_state.phase == Phase::GameOver)
        return;
    const Square &sq = m_board.square(p.position);
    emitEvent(QStringLiteral("landed"), {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}});

    switch (sq.type) {
    case SquareType::Blank:
        break;
    case SquareType::Start:
        drawCard(p, DeckType::Borstips, depth);
        break;
    case SquareType::Prison:
        p.skipTurns = sq.skipTurns;
        emitEvent(QStringLiteral("imprisoned"), {{QStringLiteral("player"), p.id}, {QStringLiteral("turns"), p.skipTurns}});
        break;
    case SquareType::GoToPrison: {
        const int prison = m_board.firstOfType(SquareType::Prison);
        if (prison > 0)
            moveTo(p, prison, MoveDirection::Jump, QStringLiteral("prison"), depth);
        break;
    }
    case SquareType::Finanstidningen:
        drawCard(p, DeckType::Finanstidningen, depth);
        if (sq.thenMoveTo > 0 && p.position == sq.number)
            moveTo(p, sq.thenMoveTo, sq.direction, QStringLiteral("square"), depth);
        break;
    case SquareType::Borstips:
        drawCard(p, DeckType::Borstips, depth);
        break;
    case SquareType::ExtraThrow:
        setPhase(Phase::AwaitRoll);
        emitEvent(QStringLiteral("extraThrow"), {{QStringLiteral("player"), p.id}});
        break;
    case SquareType::MoveTo:
        moveTo(p, sq.target, sq.direction, QStringLiteral("square"), depth);
        break;
    case SquareType::Property: {
        const Deed *deed = m_deeds.forSquare(sq.number);
        const PlayerId owner = m_state.ownerOf(sq.number);
        const QString kind = deed ? deed->kind : QString();
        if (owner == NoPlayer) {
            // Everything else is bought from the bank (rule a); the Sports
            // cabin goes to the first player who lands on it (rule k).
            if (kind != QLatin1StringView("cabin"))
                break;
            if (p.cash >= sq.price) {
                m_state.pendingSquare = sq.number;
                setPhase(Phase::AwaitBuyDecision);
                emitEvent(QStringLiteral("buyOffered"),
                          {{QStringLiteral("player"), p.id},
                           {QStringLiteral("square"), sq.number},
                           {QStringLiteral("price"), sq.price}});
            } else {
                emitEvent(QStringLiteral("cannotAfford"), {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}});
            }
        } else if (owner != p.id) {
            if (kind == QLatin1StringView("transport") || kind == QLatin1StringView("amusement")) {
                // Tickets and entrance money: step 4 (see docs/RULES.md).
                emitEvent(QStringLiteral("ruleNotImplemented"),
                          {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}, {QStringLiteral("rule"), kind}});
                break;
            }
            int discount = 0;
            const Money rent = rentFor(p, sq.number, &discount);
            if (rent <= 0)
                break;
            emitEvent(QStringLiteral("rentDue"),
                      {{QStringLiteral("player"), p.id},
                       {QStringLiteral("owner"), owner},
                       {QStringLiteral("square"), sq.number},
                       {QStringLiteral("rent"), rent},
                       {QStringLiteral("discountPercent"), discount}});
            transfer(p, m_state.findPlayer(owner), rent, QStringLiteral("rent"));
        }
        break;
    }
    case SquareType::Permit: {
        bool taken = false;
        for (const Player &o : m_state.players)
            taken = taken || o.permits.contains(sq.permit);
        if (!taken) {
            p.permits.append(sq.permit);
            emitEvent(QStringLiteral("permitGranted"), {{QStringLiteral("player"), p.id}, {QStringLiteral("permit"), sq.permit}});
        }
        break;
    }
    case SquareType::DepositCheck:
        if (p.deposit >= sq.threshold)
            moveTo(p, sq.target, sq.direction, QStringLiteral("square"), depth);
        break;
    case SquareType::StockDividendAll:
        changeCash(p, stockDividend(p), QStringLiteral("dividend"));
        break;
    case SquareType::StockLevy: {
        Money levy = 0;
        for (const QString &id : std::as_const(p.stocks)) {
            if (const StockType *st = m_securities.stock(id); st && (st->percent == 30 || st->percent == 40))
                levy += st->face * sq.percent / 100;
        }
        if (levy > 0)
            transfer(p, nullptr, levy, QStringLiteral("levy"));
        break;
    }
    case SquareType::PayDividendToOthers:
        for (Player &other : m_state.players) {
            if (other.id == p.id || other.bankrupt)
                continue;
            const Money amount = stockDividend(other, sq.stockPercent, sq.percent);
            if (amount > 0)
                transfer(p, &other, amount, QStringLiteral("dividend"));
        }
        break;
    case SquareType::FreeStock:
        // There is one free share ("Gratisaktie i Finanstidningen"); nothing
        // happens while another player holds it.
        if (const StockType *st = m_securities.freeStock(); st && !securityHeld(st->id)) {
            p.stocks.append(st->id);
            emitEvent(QStringLiteral("stockReceived"), {{QStringLiteral("player"), p.id}, {QStringLiteral("stock"), st->id}});
        }
        break;
    case SquareType::FreeBond:
        // Likewise the free bond, number 1.
        if (const BondType *bt = m_securities.freeBond(); bt && !securityHeld(bt->id)) {
            p.bonds.append(bt->id);
            emitEvent(QStringLiteral("bondReceived"), {{QStringLiteral("player"), p.id}, {QStringLiteral("bond"), bt->id}});
        }
        break;
    case SquareType::InheritedLot:
    case SquareType::BondAuction:
    case SquareType::SmallBondDraw:
    case SquareType::BankDay:
        // TODO: implement once the rule book has been transcribed.
        emitEvent(QStringLiteral("ruleNotImplemented"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}, {QStringLiteral("rule"), toString(sq.type)}});
        break;
    }
}

void GameEngine::drawCard(Player &p, DeckType deckType, int depth)
{
    if (m_rules.lapBeforeCards && p.laps == 0) {
        emitEvent(QStringLiteral("cardSkipped"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("deck"), toString(deckType)}, {QStringLiteral("reason"), QStringLiteral("firstLap")}});
        return;
    }
    Deck &deck = deckType == DeckType::Finanstidningen ? m_finanstidningen : m_borstips;
    const std::optional<Card> card = deck.draw();
    if (!card)
        return;
    emitEvent(QStringLiteral("cardDrawn"),
              {{QStringLiteral("player"), p.id},
               {QStringLiteral("deck"), toString(deckType)},
               {QStringLiteral("card"), card->id},
               {QStringLiteral("titleSv"), card->titleSv},
               {QStringLiteral("titleEn"), card->titleEn},
               {QStringLiteral("textSv"), card->textSv},
               {QStringLiteral("textEn"), card->textEn}});
    applyCardEffect(p, *card, depth);
}

void GameEngine::applyCardEffect(Player &p, const Card &card, int depth)
{
    const QJsonObject &e = card.effect;
    const QString type = e.value(QStringLiteral("type")).toString();
    const Money amount = e.value(QStringLiteral("amount")).toInteger();
    const QString reason = QStringLiteral("card");

    if (type == QLatin1StringView("cash")) {
        changeCash(p, amount, reason);
    } else if (type == QLatin1StringView("cashAll")) {
        for (Player &o : m_state.players) {
            if (!o.bankrupt)
                changeCash(o, amount, reason);
        }
    } else if (type == QLatin1StringView("collectFromEach")) {
        for (Player &o : m_state.players) {
            if (o.id != p.id && !o.bankrupt)
                transfer(o, &p, amount, reason);
        }
    } else if (type == QLatin1StringView("payEach")) {
        for (Player &o : m_state.players) {
            if (o.id != p.id && !o.bankrupt)
                transfer(p, &o, amount, reason);
        }
    } else if (type == QLatin1StringView("moveTo")) {
        moveTo(p, e.value(QStringLiteral("target")).toInt(1),
               moveDirectionFromString(e.value(QStringLiteral("direction")).toString(QStringLiteral("forward"))),
               reason, depth);
    } else if (type == QLatin1StringView("skipTurns")) {
        p.skipTurns += e.value(QStringLiteral("turns")).toInt(1);
    } else if (!type.isEmpty() && type != QLatin1StringView("none")) {
        // Printed effects that later rule steps implement (see docs/RULES.md).
        emitEvent(QStringLiteral("ruleNotImplemented"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("card"), card.id}, {QStringLiteral("rule"), type}});
    }
}

bool GameEngine::securityHeld(const QString &id) const
{
    for (const Player &o : m_state.players) {
        if (!o.bankrupt && (o.stocks.contains(id) || o.bonds.contains(id)))
            return true;
    }
    return false;
}

void GameEngine::changeCash(Player &p, Money delta, const QString &reason)
{
    if (delta == 0 || p.bankrupt)
        return;
    Money paid = 0;
    if (delta < 0) {
        paid = collect(p, -delta);
        p.cash -= paid;
    } else {
        p.cash += delta;
    }
    emitEvent(QStringLiteral("cashChanged"),
              {{QStringLiteral("player"), p.id},
               {QStringLiteral("delta"), delta < 0 ? -paid : delta},
               {QStringLiteral("cash"), p.cash},
               {QStringLiteral("reason"), reason}});
    if (delta < 0 && paid < -delta)
        declareBankrupt(p);
}

void GameEngine::transfer(Player &from, Player *to, Money amount, const QString &reason)
{
    if (amount <= 0 || from.bankrupt)
        return;
    // Rule u: a creditor gets what the debtor has, no more.
    const Money paid = collect(from, amount);
    from.cash -= paid;
    if (to)
        to->cash += paid;
    QJsonObject ev{{QStringLiteral("from"), from.id},
                   {QStringLiteral("to"), to ? to->id : NoPlayer},
                   {QStringLiteral("amount"), paid},
                   {QStringLiteral("reason"), reason}};
    if (paid < amount)
        ev.insert(QStringLiteral("owed"), amount);
    emitEvent(QStringLiteral("cashTransferred"), ev);
    if (paid < amount)
        declareBankrupt(from);
}

Money GameEngine::collect(Player &p, Money amount)
{
    if (p.cash < amount)
        raiseCash(p, amount);
    return qBound(Money(0), p.cash, amount);
}

void GameEngine::raiseCash(Player &p, Money amount)
{
    // Use bank deposits first.
    // TODO step 3: withdrawals only in the bank; mortgages; let the player choose.
    if (p.deposit > 0) {
        const Money use = qMin(p.deposit, amount - p.cash);
        p.deposit -= use;
        p.cash += use;
    }
    // Then the bank buys back what it buys back (rule b), smallest sale first.
    while (p.cash < amount) {
        int square = 0;
        QString stock;
        Money best = 0;
        for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
            const Money v = it.value() == p.id ? saleValue(it.key()) : 0;
            if (v > 0 && (best == 0 || v < best)) {
                best = v;
                square = it.key();
                stock.clear();
            }
        }
        for (const QString &id : std::as_const(p.stocks)) {
            const StockType *st = m_securities.stock(id);
            const Money v = st && st->buyBack ? *st->buyBack : 0;
            if (v > 0 && (best == 0 || v < best)) {
                best = v;
                square = 0;
                stock = id;
            }
        }
        if (best == 0)
            break;
        QJsonObject ev{{QStringLiteral("player"), p.id}, {QStringLiteral("amount"), best}};
        if (square) {
            m_state.owners.remove(square);
            m_state.buildings.remove(square);
            ev.insert(QStringLiteral("square"), square);
        } else {
            p.stocks.removeOne(stock);
            ev.insert(QStringLiteral("stock"), stock);
        }
        p.cash += best;
        emitEvent(QStringLiteral("soldToBank"), ev);
    }
}

Money GameEngine::saleValue(int square) const
{
    const Deed *d = m_deeds.forSquare(square);
    if (!d || !d->buyBack)
        return 0;
    const bool built = m_state.buildings.value(square, 0) > 0;
    return (built ? d->buyBack->built : d->buyBack->plain).value_or(0);
}

void GameEngine::declareBankrupt(Player &p)
{
    if (p.bankrupt)
        return;
    // Rule u: the bank takes over whatever is left.
    p.bankrupt = true;
    p.cash = 0;
    p.deposit = 0;
    p.stocks.clear();
    p.bonds.clear();
    for (auto it = m_state.owners.begin(); it != m_state.owners.end();) {
        if (it.value() == p.id) {
            m_state.buildings.remove(it.key());
            it = m_state.owners.erase(it);
        } else {
            ++it;
        }
    }
    emitEvent(QStringLiteral("bankrupt"), {{QStringLiteral("player"), p.id}});
    if (m_state.activePlayerCount() <= 1) {
        for (const Player &o : m_state.players) {
            if (!o.bankrupt)
                endGame(o.id, QStringLiteral("lastPlayer"));
        }
    }
}

void GameEngine::checkShareVictory(Player &p)
{
    // The object of the game: own every share except the free share.
    for (const StockType &st : m_securities.stocks) {
        if (!st.free && !p.stocks.contains(st.id))
            return;
    }
    endGame(p.id, QStringLiteral("allShares"));
}

void GameEngine::endGame(PlayerId winner, const QString &reason)
{
    if (m_state.phase == Phase::GameOver)
        return;
    m_state.winner = winner;
    m_state.phase = Phase::GameOver;
    emitEvent(QStringLiteral("gameOver"), {{QStringLiteral("winner"), winner}, {QStringLiteral("reason"), reason}});
}

Money GameEngine::rentFor(const Player &payer, int square, int *discountPercent) const
{
    if (discountPercent)
        *discountPercent = 0;
    const Deed *d = m_deeds.forSquare(square);
    if (!d || !d->rent)
        return 0;
    const bool built = m_state.buildings.value(square, 0) > 0;
    const Money base = (built ? d->rent->built : d->rent->plain).value_or(0);
    if (!built)
        return base;
    // Rule s: 10 % off per share the payer owns in a built-on property.
    int shares = 0;
    for (const QString &id : payer.stocks) {
        const StockType *st = m_securities.stock(id);
        shares += st && st->squares.contains(square) ? 1 : 0;
    }
    const int discount = qMin(100, shares * m_rules.shareDiscountPercent);
    if (discountPercent)
        *discountPercent = discount;
    return base * (100 - discount) / 100;
}

int GameEngine::buildingsLeft(const QString &type) const
{
    int used = 0;
    for (auto it = m_state.buildings.cbegin(); it != m_state.buildings.cend(); ++it) {
        const Deed *d = m_deeds.forSquare(it.key());
        used += it.value() > 0 && d && d->building == type ? 1 : 0;
    }
    return m_rules.buildingSupply.value(type, 0) - used;
}

QList<Offer> GameEngine::computePurchases(const Player &p) const
{
    QList<Offer> offers;
    if (p.bankrupt || p.id != m_state.currentPlayerId()
        || (m_state.phase != Phase::AwaitRoll && m_state.phase != Phase::AwaitEndTurn)
        || !m_rules.isBuySquare(p.position))
        return offers;
    // Rule a: any unowned plot, traffic or amusement place, and any share.
    // The Sports cabin, the inherited plot, the site permits and Koncernen
    // are not sold here.
    static const QStringList kinds{QStringLiteral("residential"), QStringLiteral("commercial"),
                                   QStringLiteral("industrial"), QStringLiteral("transport"),
                                   QStringLiteral("amusement")};
    for (const Deed &d : m_deeds.deeds) {
        if (d.squares.size() != 1 || !kinds.contains(d.kind) || !d.price || m_state.owners.contains(d.square()))
            continue;
        Offer o;
        o.kind = QStringLiteral("plot");
        o.square = d.square();
        o.price = *d.price;
        offers.append(o);
    }
    for (const StockType &st : m_securities.stocks) {
        if (st.free || securityHeld(st.id))
            continue;
        Offer o;
        o.kind = QStringLiteral("stock");
        o.stock = st.id;
        o.price = st.face;
        offers.append(o);
    }
    return offers;
}

QList<Offer> GameEngine::computeBuilds(const Player &p) const
{
    QList<Offer> offers;
    if (p.bankrupt || p.id != m_state.currentPlayerId()
        || m_state.phase == Phase::Lobby || m_state.phase == Phase::GameOver)
        return offers;
    // Rule a: on your own plot when you pass or stop on it, one building each.
    static const QStringList kinds{QStringLiteral("residential"), QStringLiteral("commercial"),
                                   QStringLiteral("industrial")};
    QList<int> seen;
    for (int square : m_state.turnSquares) {
        if (seen.contains(square))
            continue;
        seen.append(square);
        const Deed *d = m_deeds.forSquare(square);
        if (!d || !kinds.contains(d->kind) || d->building.isEmpty() || m_state.ownerOf(square) != p.id
            || m_state.buildings.value(square, 0) > 0 || buildingsLeft(d->building) <= 0)
            continue;
        Offer o;
        o.kind = QStringLiteral("build");
        o.square = square;
        o.building = d->building;
        o.price = d->buildCost;
        offers.append(o);
    }
    return offers;
}

void GameEngine::refreshOffers()
{
    const Player *p = m_state.currentPlayer();
    m_state.purchases = p ? computePurchases(*p) : QList<Offer>();
    m_state.builds = p ? computeBuilds(*p) : QList<Offer>();
}

Money GameEngine::stockDividend(const Player &p, int stockPercentFilter, int overridePercent) const
{
    Money total = 0;
    for (const QString &id : p.stocks) {
        const StockType *st = m_securities.stock(id);
        if (!st || (stockPercentFilter && st->percent != stockPercentFilter))
            continue;
        total += overridePercent ? st->face * overridePercent / 100 : st->dividend;
    }
    return total;
}

} // namespace finans
