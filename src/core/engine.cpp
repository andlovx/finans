// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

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
const Offer *findOffer(const QList<Offer> &offers, std::initializer_list<const char *> kinds, int square,
                       const QString &id = {})
{
    for (const Offer &o : offers) {
        bool kindOk = false;
        for (const char *k : kinds)
            kindOk = kindOk || o.kind == QLatin1StringView(k);
        if (kindOk && (square ? o.square == square : o.stock == id))
            return &o;
    }
    return nullptr;
}
// The result points into `offers`, so they must outlive it: keep the list
// in a variable, not a temporary.
const Offer *findOffer(QList<Offer> &&offers, std::initializer_list<const char *> kinds, int square,
                       const QString &id = {}) = delete;
bool isDouble(const QList<int> &dice)
{
    return dice.size() >= 2 && dice.at(0) == dice.at(1);
}
QList<int> intList(const QJsonValue &v)
{
    QList<int> out;
    for (const QJsonValue &e : v.toArray())
        out.append(e.toInt());
    return out;
}
const QString kBuy = QStringLiteral("buy");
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
    m_prisonSquare = m_board.isValid() ? m_board.firstOfType(SquareType::Prison) : 0;
    // Börstips "Växel": the square where the bill falls due.
    for (const Card &c : m_borstips.cards()) {
        if (c.effect.value(QStringLiteral("type")).toString() == QLatin1StringView("bill"))
            m_billSquare = c.effect.value(QStringLiteral("dueOnSquare")).toInt();
    }
}

void GameEngine::reseed(const QByteArray &seed)
{
    quint32 words[8] = {};
    for (qsizetype i = 0; i < seed.size() && i < qsizetype(sizeof words); ++i)
        words[i / 4] |= quint32(quint8(seed.at(i))) << (8 * (i % 4));
    m_rng = QRandomGenerator(words, 8);
}

std::unique_ptr<GameEngine> GameEngine::clone(quint32 seed, PlayerId viewer) const
{
    auto copy = std::make_unique<GameEngine>(m_board, m_deeds, m_finanstidningen, m_borstips, m_securities, m_rules, seed);
    copy->m_state = m_state;
    copy->m_bids = m_bids;
    copy->m_noFinanstidningen = m_noFinanstidningen;
    if (viewer != NoPlayer) {
        copy->m_finanstidningen.shuffle(copy->m_rng);
        copy->m_borstips.shuffle(copy->m_rng);
        for (auto it = copy->m_bids.begin(); it != copy->m_bids.end();)
            it = it.key() == viewer ? std::next(it) : copy->m_bids.erase(it);
    }
    return copy;
}

QList<Command> GameEngine::legalCommands(PlayerId who) const
{
    QList<Command> out;
    // A player who has just gone bankrupt still ends the turn; the engine
    // offers no business to a bankrupt player.
    const Player *p = m_state.findPlayer(who);
    if (!p)
        return out;
    const auto add = [&](CommandType type, QJsonObject args = {}) {
        Command c;
        c.type = type;
        c.player = who;
        c.args = std::move(args);
        out.append(c);
    };
    const auto amount = [](Money m) { return QJsonObject{{QStringLiteral("amount"), m}}; };

    // In debt: loans and sales, or the engine's suggestion; the others wait.
    if (!m_state.debts.isEmpty()) {
        if (!m_state.debtOf(who) || m_state.phase == Phase::GameOver)
            return out;
        add(CommandType::SettleDebt);
        for (const Offer &o : computeLoans(*p)) {
            if (o.kind == QLatin1StringView("mortgage"))
                add(CommandType::Mortgage, {{QStringLiteral("square"), o.square}});
        }
        for (const Offer &o : computeSales(*p)) {
            if (o.kind == QLatin1StringView("sellStock"))
                add(CommandType::SellToBank, {{QStringLiteral("stock"), o.stock}});
            else
                add(CommandType::SellToBank, {{QStringLiteral("square"), o.square}});
        }
        return out;
    }

    switch (m_state.phase) {
    case Phase::Lobby:
    case Phase::GameOver:
        return out;
    case Phase::AwaitBids: {
        if (!m_state.auctionBidders.contains(who))
            return out;
        add(CommandType::PlaceBid, amount(0));
        // The minimum, and a few steps up to everything the bidder has.
        const Money min = m_state.auctionMinimum;
        QList<Money> bids{min, min + 1000, min + 3000, min + 6000, p->cash};
        Money last = 0;
        for (Money b : std::as_const(bids)) {
            if (b > 0 && b >= min && b <= p->cash && b > last) {
                add(CommandType::PlaceBid, amount(b));
                last = b;
            }
        }
        return out;
    }
    case Phase::AwaitChoice: {
        if (m_state.choices.isEmpty() || m_state.choices.first().player != who)
            return out;
        const Choice &c = m_state.choices.first();
        const Money cash = purse(*p).cash;
        Money raised = 0;
        for (const Offer &o : c.plan)
            raised += o.price;
        for (const QString &option : c.options) {
            const Money cost = c.cost(option);
            if (cash >= cost)
                add(CommandType::Choose, {{QStringLiteral("option"), option}});
            else if (!c.plan.isEmpty() && cash + raised >= cost) // rule b: with the suggested loans and sales
                add(CommandType::Choose, {{QStringLiteral("option"), option}, {QStringLiteral("raise"), true}});
        }
        return out;
    }
    case Phase::AwaitBuyDecision:
        if (who != m_state.currentPlayerId())
            return out;
        if (purse(*p).cash >= m_board.square(m_state.pendingSquare).price)
            add(CommandType::BuyProperty);
        add(CommandType::DeclineProperty);
        return out;
    case Phase::AwaitRoll:
    case Phase::AwaitEndTurn:
        break;
    }
    if (who != m_state.currentPlayerId())
        return out;

    // The offers are worked out for the current player after every command.
    for (const Offer &o : m_state.purchases) {
        if (p->cash < o.price)
            continue;
        if (o.kind == QLatin1StringView("stock"))
            add(CommandType::BuyStock, {{QStringLiteral("stock"), o.stock}});
        else if (o.kind == QLatin1StringView("bond"))
            add(CommandType::BuyBond, {{QStringLiteral("bond"), o.stock}});
        else
            add(CommandType::BuyProperty, {{QStringLiteral("square"), o.square}});
    }
    for (const Offer &o : m_state.builds) {
        if (p->cash >= o.price)
            add(CommandType::Build, {{QStringLiteral("square"), o.square}});
    }
    for (const Offer &o : m_state.loans) {
        if (o.kind == QLatin1StringView("mortgage"))
            add(CommandType::Mortgage, {{QStringLiteral("square"), o.square}});
        else if (p->cash >= o.price)
            add(CommandType::Redeem, {{QStringLiteral("square"), o.square}});
    }
    for (const Offer &o : m_state.sales) {
        if (o.kind == QLatin1StringView("sellStock"))
            add(CommandType::SellToBank, {{QStringLiteral("stock"), o.stock}});
        else
            add(CommandType::SellToBank, {{QStringLiteral("square"), o.square}});
    }
    if (m_state.canDeposit) {
        // Half the cash, or all but a little for the road.
        for (Money m : {p->cash / 2, p->cash - 3000}) {
            if (m > 0 && (out.isEmpty() || out.last().type != CommandType::Deposit
                          || out.last().args.value(QStringLiteral("amount")).toInteger() != m))
                add(CommandType::Deposit, amount(m));
        }
    }
    if (m_state.canWithdraw) {
        add(CommandType::Withdraw, amount(p->deposit)); // everything, with interest (rule m)
        if (p->deposit >= 2)
            add(CommandType::Withdraw, amount(p->deposit / 2));
    }
    add(m_state.phase == Phase::AwaitRoll ? CommandType::RollDice : CommandType::EndTurn);
    return out;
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

QJsonObject GameEngine::saveJson() const
{
    QJsonObject bids;
    for (auto it = m_bids.cbegin(); it != m_bids.cend(); ++it)
        bids.insert(QString::number(it.key()), it.value());
    return {
        {QStringLiteral("version"), SaveVersion},
        {QStringLiteral("rules"), m_rules.toJson()},
        {QStringLiteral("state"), m_state.toJson()},
        {QStringLiteral("finanstidningen"), m_finanstidningen.saveJson()},
        {QStringLiteral("borstips"), m_borstips.saveJson()},
        {QStringLiteral("bids"), bids},
        {QStringLiteral("noFinanstidningen"), m_noFinanstidningen},
    };
}

std::unique_ptr<GameEngine> GameEngine::restore(const QJsonObject &save, quint32 seed, QString *error)
{
    const auto fail = [error](const QString &e) {
        if (error)
            *error = e;
        return nullptr;
    };
    if (save.value(QStringLiteral("version")).toInt() != SaveVersion)
        return fail(QStringLiteral("Unknown save version"));
    auto e = createDefault(Rules::fromJson(save.value(QStringLiteral("rules")).toObject()), seed, error);
    if (!e)
        return nullptr;
    e->m_state = GameState::fromJson(save.value(QStringLiteral("state")).toObject());
    if (e->m_state.players.empty() || e->m_state.phase == Phase::Lobby)
        return fail(QStringLiteral("The save holds no game"));
    if (!e->m_finanstidningen.restore(save.value(QStringLiteral("finanstidningen")).toObject())
        || !e->m_borstips.restore(save.value(QStringLiteral("borstips")).toObject()))
        return fail(QStringLiteral("The save's cards do not match this version of the game"));
    const QJsonObject bids = save.value(QStringLiteral("bids")).toObject();
    for (auto it = bids.constBegin(); it != bids.constEnd(); ++it)
        e->m_bids.insert(it.key().toInt(), it.value().toInteger());
    e->m_noFinanstidningen = save.value(QStringLiteral("noFinanstidningen")).toBool();
    e->refreshOffers();
    return e;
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
    // The order of play is decided by drawing lots.
    m_state.order.clear();
    for (const Player &p : m_state.players)
        m_state.order.append(p.id);
    if (m_rules.drawLots) {
        for (qsizetype i = m_state.order.size() - 1; i > 0; --i)
            m_state.order.swapItemsAt(i, m_rng.bounded(static_cast<int>(i + 1)));
    }
    m_state.currentIndex = 0;
    m_state.turn = 1;
    QJsonArray order;
    for (PlayerId id : m_state.order)
        order.append(id);
    emitEvent(QStringLiteral("gameStarted"), {{QStringLiteral("rules"), m_rules.toJson()}, {QStringLiteral("order"), order}});
    beginTurn(false);
    refreshOffers();
    emit stateChanged();
    return {};
}

Player &GameEngine::current()
{
    return m_state.players[static_cast<std::size_t>(m_state.playerAt(m_state.currentIndex))];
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
    // While a choice is pending, remember where the game goes on afterwards.
    if (m_state.phase == Phase::AwaitChoice && !m_state.choices.isEmpty()) {
        m_state.resumePhase = phase;
        return;
    }
    m_state.phase = phase;
}

void GameEngine::beginTurn(bool advance)
{
    const int n = static_cast<int>(m_state.players.size());
    if (advance) {
        // Rule h: a site permit used on the turn that ends goes back to the bank.
        returnPermits(current());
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
    m_state.boughtThisTurn.clear();
    m_state.builtThisTurn.clear();
    m_state.undoable.clear();
    m_state.bondPurchase = false;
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
    else if (!m_state.debts.isEmpty() && settleDebts()) {
        afterCommand();
        refreshOffers();
        emit stateChanged();
    }
    return r;
}

GameEngine::Result GameEngine::applyCommand(const Command &cmd)
{
    if (m_state.phase == Phase::Lobby)
        return Result::fail(QStringLiteral("Game has not started"));
    if (m_state.phase == Phase::GameOver)
        return Result::fail(QStringLiteral("Game is over"));
    // A debt is settled before anything else: with loans and sales.
    if (cmd.type == CommandType::SettleDebt)
        return settleDebt(cmd);
    if (!m_state.debts.isEmpty() && cmd.type != CommandType::Mortgage && cmd.type != CommandType::SellToBank)
        return Result::fail(QStringLiteral("Waiting for a debt to be settled"));
    if (cmd.type == CommandType::PlaceBid)
        return placeBid(cmd);
    if (cmd.type == CommandType::Choose)
        return choose(cmd);
    // Rule h: a bid for another player's site permit, by any player.
    if (cmd.type == CommandType::BidForPermit)
        return bidForPermit(cmd);
    // Rule b: loans and sales to the bank at any time, by any player.
    if ((cmd.type == CommandType::Mortgage || cmd.type == CommandType::SellToBank))
        return bankDeal(cmd);
    if (m_state.phase == Phase::AwaitBids)
        return Result::fail(QStringLiteral("Waiting for bids"));
    if (m_state.phase == Phase::AwaitChoice)
        return Result::fail(QStringLiteral("Waiting for a choice"));
    if (cmd.player != current().id)
        return Result::fail(QStringLiteral("Not your turn"));

    Player &p = current();
    switch (cmd.type) {
    case CommandType::RollDice: {
        if (m_state.phase != Phase::AwaitRoll)
            return Result::fail(QStringLiteral("You cannot roll now"));
        // Rule a: building only on the squares of the latest throw; an extra
        // throw starts afresh. House rule: purchases are undone before it.
        m_state.turnSquares.clear();
        m_state.undoable.clear();
        // "Goda tider": car and train passengers move 1–10 steps without throwing.
        const QJsonObject free = headlineEffect().value(QStringLiteral("vehicleStepsWithoutDice")).toObject();
        if (!p.vehicle.isEmpty() && free.value(QStringLiteral("vehicles")).toArray().contains(p.vehicle)) {
            Choice c;
            c.kind = QStringLiteral("freeSteps");
            c.player = p.id;
            for (int n = free.value(QStringLiteral("min")).toInt(1); n <= free.value(QStringLiteral("max")).toInt(10); ++n)
                c.options.append(QString::number(n));
            pushChoice(c);
            break;
        }
        const QList<int> dice = rollDice();
        m_state.lastDice = dice;
        emitEvent(QStringLiteral("diceRolled"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("dice"), toJsonArray(dice)}});
        setPhase(Phase::AwaitEndTurn); // landing may override (buy offer, extra throw)
        // Börstips "Anhållen": the bail comes back with a double.
        if (p.bail > 0) {
            const Money bail = p.bail;
            p.bail = 0;
            if (isDouble(dice))
                changeCash(p, bail, QStringLiteral("bail"));
        }
        int steps = diceSteps(dice);
        if (const Deed *v = vehicleDeed(p)) {
            if (v->addOrSubtract) {
                // The boat: one step more or less, as the passenger chooses.
                Choice c;
                c.kind = QStringLiteral("harbourStep");
                c.player = p.id;
                c.options = {QStringLiteral("plus"), QStringLiteral("minus")};
                c.data = {{QStringLiteral("steps"), steps}, {QStringLiteral("step"), v->addOrSubtract}};
                pushChoice(c);
                break;
            }
            steps += v->addSteps;
        }
        walk(p, steps, 0, false, QStringLiteral("dice"));
        break;
    }
    case CommandType::BuyProperty: {
        const int requested = cmd.args.value(QStringLiteral("square")).toInt(0);
        if (m_state.phase == Phase::AwaitBuyDecision && (requested == 0 || requested == m_state.pendingSquare)) {
            // The Sports cabin, offered to the first player who lands on it.
            const Square &sq = m_board.square(m_state.pendingSquare);
            if (purse(p).cash < sq.price)
                return Result::fail(QStringLiteral("Not enough cash"));
            purse(p).cash -= sq.price;
            m_state.owners.insert(sq.number, p.id);
            m_state.boughtThisTurn.append(sq.number);
            noteCartelPlot(p, sq.number);
            emitEvent(QStringLiteral("propertyBought"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}, {QStringLiteral("price"), sq.price}});
            m_state.pendingSquare = 0;
            setPhase(Phase::AwaitEndTurn);
            break;
        }
        // Rule a: from the bank, on squares 44–60 or 30 (or anywhere with site permit A).
        const QList<Offer> offers = computePurchases(p);
        const Offer *o = findOffer(offers, {"plot", "group"}, requested);
        if (!o)
            return Result::fail(QStringLiteral("You cannot buy that now"));
        if (p.cash < o->price)
            return Result::fail(QStringLiteral("Not enough cash"));
        const Offer offer = *o;
        if (offer.kind == QLatin1StringView("group")) {
            buyGroup(p, offer.price);
            usePermit(p, offer.permit);
        } else {
            BankPurchase b;
            b.kind = QStringLiteral("plot");
            b.square = requested;
            b.price = offer.price;
            b.permit = offer.permit;
            b.cartelPlot = m_state.cartel.has(p.id) && !m_state.cartel.plots.contains(requested);
            const bool permitWasInUse = p.permitsInUse.contains(offer.permit);
            p.cash -= offer.price;
            m_state.owners.insert(requested, p.id);
            m_state.boughtThisTurn.append(requested);
            noteCartelPlot(p, requested);
            emitEvent(QStringLiteral("propertyBought"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), requested}, {QStringLiteral("price"), offer.price}});
            usePermit(p, offer.permit);
            noteBankPurchase(p, b, permitWasInUse);
        }
        break;
    }
    case CommandType::BuyStock: {
        const QString id = cmd.args.value(QStringLiteral("stock")).toString();
        const QList<Offer> offers = computePurchases(p);
        const Offer *o = findOffer(offers, {"stock"}, 0, id);
        if (!o)
            return Result::fail(QStringLiteral("You cannot buy that now"));
        if (p.cash < o->price)
            return Result::fail(QStringLiteral("Not enough cash"));
        const Offer offer = *o;
        const bool permitWasInUse = p.permitsInUse.contains(offer.permit);
        p.cash -= offer.price;
        p.stocks.append(id);
        emitEvent(QStringLiteral("stockBought"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("stock"), id}, {QStringLiteral("price"), offer.price}});
        usePermit(p, offer.permit);
        noteBankPurchase(p, {QStringLiteral("stock"), 0, id, offer.price, offer.permit}, permitWasInUse);
        checkShareVictory(p);
        break;
    }
    case CommandType::Build: {
        const int square = cmd.args.value(QStringLiteral("square")).toInt(0);
        const QList<Offer> offers = computeBuilds(p);
        const Offer *o = findOffer(offers, {"build"}, square);
        if (!o)
            return Result::fail(QStringLiteral("You cannot build there now"));
        const Offer offer = *o;
        if (p.cash < offer.price) {
            // Rule b: with args.raise the loans and sales the engine
            // suggests come first; the plot built on is not sold.
            if (!cmd.args.value(QStringLiteral("raise")).toBool())
                return Result::fail(QStringLiteral("Not enough cash"));
            const QList<Offer> plan = raisePlan(p, offer.price, square);
            Money raised = 0;
            for (const Offer &r : plan)
                raised += r.price;
            if (p.cash + raised < offer.price)
                return Result::fail(QStringLiteral("Not enough cash"));
            applyRaisePlan(p, plan, offer.price);
        }
        p.cash -= offer.price;
        m_state.buildings.insert(square, 1);
        m_state.builtThisTurn.append(square);
        if (m_state.cartel.has(p.id))
            m_state.cartel.buildings.append(square);
        emitEvent(QStringLiteral("built"),
                  {{QStringLiteral("player"), p.id},
                   {QStringLiteral("square"), square},
                   {QStringLiteral("building"), offer.building},
                   {QStringLiteral("price"), offer.price}});
        usePermit(p, offer.permit);
        break;
    }
    case CommandType::Deposit:
    case CommandType::Withdraw: {
        const Money amount = cmd.args.value(QStringLiteral("amount")).toInteger();
        if (cmd.type == CommandType::Deposit) {
            // Rule m: after the first lap, and not again until a lap later.
            if (!canDeposit(p))
                return Result::fail(QStringLiteral("You cannot deposit now"));
            if (amount <= 0 || amount > p.cash)
                return Result::fail(QStringLiteral("Invalid amount"));
            p.cash -= amount;
            p.deposit += amount;
            p.depositLap = p.laps;
            emitEvent(QStringLiteral("deposited"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("amount"), amount}, {QStringLiteral("deposit"), p.deposit}});
        } else {
            // Rule b: a full lap between deposit and withdrawal. Rule m:
            // interest only when everything is taken out.
            if (!canWithdraw(p))
                return Result::fail(QStringLiteral("You cannot withdraw now"));
            if (amount <= 0 || amount > p.deposit)
                return Result::fail(QStringLiteral("Invalid amount"));
            const Money interest = amount == p.deposit ? amount * m_rules.interestPercent / 100 : 0;
            p.deposit -= amount;
            p.cash += amount + interest;
            emitEvent(QStringLiteral("withdrew"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("amount"), amount}, {QStringLiteral("interest"), interest}});
        }
        break;
    }
    case CommandType::Redeem: {
        const int square = cmd.args.value(QStringLiteral("square")).toInt();
        const QList<Offer> offers = computeLoans(p);
        const Offer *o = findOffer(offers, {"redeem"}, square);
        if (!o)
            return Result::fail(QStringLiteral("You cannot redeem that now"));
        const Money amount = o->price;
        if (p.cash < amount)
            return Result::fail(QStringLiteral("Not enough cash"));
        m_state.mortgages.remove(square);
        p.cash -= amount;
        emitEvent(QStringLiteral("redeemed"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), square}, {QStringLiteral("amount"), amount}});
        break;
    }
    case CommandType::Mortgage:
    case CommandType::SellToBank:
        break; // handled above (bankDeal)
    case CommandType::BuyBond: {
        const QString id = cmd.args.value(QStringLiteral("bond")).toString();
        const QList<Offer> offers = computePurchases(p);
        const Offer *o = findOffer(offers, {"bond"}, 0, id);
        if (!o)
            return Result::fail(QStringLiteral("You cannot buy that bond now"));
        if (p.cash < o->price)
            return Result::fail(QStringLiteral("Not enough cash"));
        const Money price = o->price;
        p.cash -= price;
        p.bonds.append(id);
        m_state.bondPurchase = false; // one bond (rule a)
        emitEvent(QStringLiteral("bondBought"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("bond"), id}, {QStringLiteral("price"), price}});
        noteBankPurchase(p, {QStringLiteral("bond"), 0, id, price, {}}, true);
        break;
    }
    case CommandType::BidForPermit:
        break; // handled above (bidForPermit)
    case CommandType::SettleDebt:
        break; // handled above (settleDebt)
    case CommandType::UndoPurchase: {
        Result r = undoPurchase(p, cmd);
        if (!r.ok)
            return r;
        break;
    }
    case CommandType::AuctionCard: {
        // Börstips "Fängelsefri": "keep it or sell it to the highest bidder".
        const QString card = cmd.args.value(QStringLiteral("card")).toString();
        if (!canDoBusiness(p) || !p.cards.contains(card))
            return Result::fail(QStringLiteral("You cannot sell that card now"));
        if (!startCardAuction(p, card))
            return Result::fail(QStringLiteral("Nobody can bid"));
        break;
    }
    case CommandType::PlaceBid:
    case CommandType::Choose:
        break; // handled above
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
        // Square 45: business is done, now to prison (rule i).
        if (p.prisonPending) {
            p.prisonPending = false;
            sendToPrison(p, 0);
        }
        if (m_state.phase != Phase::GameOver)
            beginTurn(true);
        break;
    }
    }
    afterCommand();
    refreshOffers();
    emit stateChanged();
    return {};
}

// --- Choices ---------------------------------------------------------------

void GameEngine::pushChoice(const Choice &c)
{
    if (m_state.phase == Phase::GameOver)
        return;
    if (m_state.phase != Phase::AwaitChoice) {
        m_state.resumePhase = m_state.phase;
        m_state.phase = Phase::AwaitChoice;
    }
    m_state.choices.append(c);
    emitEvent(QStringLiteral("choiceOffered"), c.toJson());
}

GameEngine::Result GameEngine::choose(const Command &cmd)
{
    if (m_state.phase != Phase::AwaitChoice || m_state.choices.isEmpty())
        return Result::fail(QStringLiteral("Nothing to choose"));
    const Choice c = m_state.choices.first();
    if (cmd.player != c.player)
        return Result::fail(QStringLiteral("Not your choice"));
    const QString option = cmd.args.value(QStringLiteral("option")).toString();
    if (!c.options.contains(option))
        return Result::fail(QStringLiteral("Invalid option"));
    Player &member = *m_state.findPlayer(c.player);
    Player &chooser = purse(member);
    if (const Money cost = c.cost(option); chooser.cash < cost) {
        // Rule b and the house rule: loans and sales to pay for it; with
        // args.raise the ones the engine suggests are taken first.
        if (!cmd.args.value(QStringLiteral("raise")).toBool() || cartelMemberOnly(member))
            return Result::fail(QStringLiteral("Not enough cash"));
        const QList<Offer> plan = raisePlan(chooser, cost);
        Money raised = 0;
        for (const Offer &o : plan)
            raised += o.price;
        if (chooser.cash + raised < cost)
            return Result::fail(QStringLiteral("Not enough cash"));
        applyRaisePlan(chooser, plan, cost);
    }

    m_state.choices.removeFirst();
    emitEvent(QStringLiteral("choiceMade"),
              {{QStringLiteral("player"), c.player}, {QStringLiteral("kind"), c.kind}, {QStringLiteral("option"), option}});
    if (m_state.choices.isEmpty())
        m_state.phase = m_state.resumePhase;
    resolveChoice(c, option);
    afterCommand();
    refreshOffers();
    emit stateChanged();
    return {};
}

void GameEngine::dropChoicesOf(PlayerId id)
{
    for (qsizetype i = m_state.choices.size() - 1; i >= 0; --i) {
        const Choice &c = m_state.choices.at(i);
        if (c.player == id || c.data.value(QStringLiteral("buyer")).toInt(NoPlayer) == id)
            m_state.choices.removeAt(i);
    }
    if (m_state.choices.isEmpty() && m_state.phase == Phase::AwaitChoice)
        m_state.phase = m_state.resumePhase;
}

void GameEngine::resolveChoice(const Choice &c, const QString &option)
{
    Player *p = m_state.findPlayer(c.player);
    if (!p || p->bankrupt)
        return;
    const QJsonObject &d = c.data;
    const int depth = d.value(QStringLiteral("depth")).toInt();
    if (c.kind == QLatin1StringView("sellTicket")) {
        Player *buyer = m_state.findPlayer(d.value(QStringLiteral("buyer")).toInt(NoPlayer));
        if (!buyer || buyer->bankrupt)
            return;
        if (option == QLatin1StringView("sell"))
            giveTicket(*buyer, d, true);
        else
            emitEvent(QStringLiteral("ticketRefused"),
                      {{QStringLiteral("player"), buyer->id}, {QStringLiteral("owner"), p->id}, {QStringLiteral("square"), d.value(QStringLiteral("square"))}});
    } else if (c.kind == QLatin1StringView("buyTicket")) {
        if (option == kBuy)
            giveTicket(*p, d);
    } else if (c.kind == QLatin1StringView("harbourStep")) {
        const int step = d.value(QStringLiteral("step")).toInt(1);
        const int steps = d.value(QStringLiteral("steps")).toInt() + (option == QLatin1StringView("plus") ? step : -step);
        walk(*p, steps, 0, false, QStringLiteral("dice"));
    } else if (c.kind == QLatin1StringView("freeSteps")) {
        setPhase(Phase::AwaitEndTurn);
        emitEvent(QStringLiteral("freeSteps"), {{QStringLiteral("player"), p->id}, {QStringLiteral("steps"), option.toInt()}});
        walk(*p, option.toInt(), 0, false, QStringLiteral("dice"));
    } else if (c.kind == QLatin1StringView("cabinShortcut")) {
        if (option == QLatin1StringView("go")) {
            // The Sports cabin: on to square 51, without a gratuity.
            movePlayer(*p, {d.value(QStringLiteral("square")).toInt()}, QStringLiteral("jump"), false);
            resolveLanding(*p, depth + 1);
        }
    } else if (c.kind == QLatin1StringView("moveDirection")) {
        if (option == QLatin1StringView("stay"))
            return;
        m_noFinanstidningen = d.value(QStringLiteral("noFinanstidningen")).toBool();
        walk(*p, d.value(QStringLiteral("steps")).toInt(), depth + 1, option == QLatin1StringView("back"), QStringLiteral("card"));
        m_noFinanstidningen = false;
    } else if (c.kind == QLatin1StringView("ownPlot")) {
        moveTo(*p, option.toInt(), MoveDirection::Jump, QStringLiteral("card"), depth);
    } else if (c.kind == QLatin1StringView("bail")) {
        if (option == QLatin1StringView("pay")) {
            const Money bail = d.value(QStringLiteral("bail")).toInteger();
            transfer(*p, nullptr, bail, QStringLiteral("bail"));
            p->bail += bail;
        } else {
            sendToPrison(*p, depth);
        }
    } else if (c.kind == QLatin1StringView("sellPermit")) {
        // The owner (p) answers a bid; the buyer must still have the money.
        Player *buyer = m_state.findPlayer(d.value(QStringLiteral("buyer")).toInt(NoPlayer));
        const QString permit = d.value(QStringLiteral("permit")).toString();
        const Money price = d.value(QStringLiteral("price")).toInteger();
        if (option != QLatin1StringView("sell") || !buyer || buyer->bankrupt || !p->permits.contains(permit)
            || p->permitsInUse.contains(permit) || purse(*buyer).cash < price) {
            emitEvent(QStringLiteral("permitRefused"),
                      {{QStringLiteral("player"), p->id}, {QStringLiteral("buyer"), d.value(QStringLiteral("buyer"))}, {QStringLiteral("permit"), permit}});
            return;
        }
        purse(*buyer).cash -= price;
        purse(*p).cash += price;
        p->permits.removeOne(permit);
        buyer->permits.append(permit);
        emitEvent(QStringLiteral("permitSold"),
                  {{QStringLiteral("player"), buyer->id}, {QStringLiteral("seller"), p->id},
                   {QStringLiteral("permit"), permit}, {QStringLiteral("price"), price}});
    } else if (c.kind == QLatin1StringView("joinCartel")) {
        answerCartel(p->id, option == QLatin1StringView("join"));
    } else if (c.kind == QLatin1StringView("drawBond")) {
        // Rule t: the bond chosen (by its number), then the draw.
        if (option != QLatin1StringView("skip")) {
            for (const BondType &bt : m_securities.bonds) {
                if (bt.id != option || bt.free || securityHeld(bt.id) || p->cash < bt.face)
                    continue;
                p->cash -= bt.face;
                p->bonds.append(bt.id);
                emitEvent(QStringLiteral("bondBought"),
                          {{QStringLiteral("player"), p->id}, {QStringLiteral("bond"), bt.id}, {QStringLiteral("price"), bt.face}});
            }
        }
        QList<Money> prizes;
        for (const QJsonValue &v : d.value(QStringLiteral("prizes")).toArray())
            prizes.append(v.toInteger());
        runBondDraw(prizes, d.value(QStringLiteral("draw")).toString());
    } else if (c.kind == QLatin1StringView("buyBond")) {
        // "Goda tider" on square 60: the bond picked by its number.
        const BondType *bond = m_securities.bond(option);
        if (!bond || bond->free || securityHeld(bond->id) || purse(*p).cash < bond->face)
            return;
        purse(*p).cash -= bond->face;
        p->bonds.append(bond->id);
        // The players after this one pick among the bonds that are left.
        for (Choice &later : m_state.choices) {
            if (later.kind == QLatin1StringView("buyBond"))
                later.options.removeOne(bond->id);
        }
        emitEvent(QStringLiteral("bondBought"),
                  {{QStringLiteral("player"), p->id}, {QStringLiteral("bond"), bond->id}, {QStringLiteral("price"), bond->face}});
    } else if (c.kind == QLatin1StringView("pickBond")) {
        // The bond auction's winner, who has paid, picks the bond.
        const BondType *bond = m_securities.bond(option);
        if (bond && !bond->free && !securityHeld(bond->id))
            finishBondAuction(p, bond->id, d.value(QStringLiteral("amount")).toInteger());
    }
}

// --- Moving ----------------------------------------------------------------

int GameEngine::diceSteps(const QList<int> &dice) const
{
    const QJsonObject head = headlineEffect();
    int steps = 0;
    for (int d : dice)
        steps += d;
    // "Dåliga tider": only the die showing the fewest pips counts.
    if (head.value(QStringLiteral("lowestDieOnly")).toBool() && !dice.isEmpty())
        steps = *std::min_element(dice.cbegin(), dice.cend());
    // "Goda tider": add 5.
    return steps + head.value(QStringLiteral("addToDice")).toInt();
}

void GameEngine::walk(Player &p, int steps, int depth, bool back, const QString &reason)
{
    if (steps <= 0)
        return;
    QList<int> path;
    if (back) {
        int pos = p.position;
        for (int i = 0; i < steps; ++i) {
            pos = m_board.previous(pos);
            path.append(pos);
        }
    } else {
        path = m_board.forwardPath(p.position, steps, m_rules.stopAtStart);
    }
    movePlayer(p, path, reason);
    resolveLanding(p, depth);
}

void GameEngine::movePlayer(Player &p, const QList<int> &path, const QString &reason, bool gratuity)
{
    if (path.isEmpty())
        return;
    const int from = p.position;
    const bool jump = reason == QLatin1StringView("jump");
    // A lap is completed when a forward walk reaches or passes square 1.
    const bool forward = !jump && path.first() == m_board.next(from);
    m_cameRound = forward && path.contains(1) && from != 1;
    if (m_cameRound) {
        ++p.laps;
        emitEvent(QStringLiteral("lapCompleted"), {{QStringLiteral("player"), p.id}, {QStringLiteral("laps"), p.laps}});
        // The cartel ends when its director has gone two laps.
        if (m_state.cartel.director == p.id && p.laps >= m_state.cartel.startLaps + m_rules.cartelLaps)
            m_state.cartel.dissolvePending = true;
        // Börstips "Växel": falls due once square 60 has been passed.
        if (p.bill > 0) {
            p.billDue += p.bill;
            p.bill = 0;
        }
    }
    p.position = path.last();
    // Squares passed or stopped on, for building (rule a). A jump only stops.
    if (p.id == m_state.currentPlayerId()) {
        if (jump)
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
    // Rule o: moving into the bank (square 44 onward) earns a gratuity.
    const int entry = m_rules.bankEntrySquare;
    const bool enters = from < entry
        && (jump ? p.position >= entry : std::any_of(path.cbegin(), path.cend(), [entry](int n) { return n >= entry; }));
    if (!enters)
        return;
    // Rule f: the vehicle goes back to its traffic place at the bank.
    if (!p.vehicle.isEmpty()) {
        emitEvent(QStringLiteral("vehicleReturned"), {{QStringLiteral("player"), p.id}, {QStringLiteral("vehicle"), p.vehicle}});
        p.vehicle.clear();
        p.ticketPrice = 0;
    }
    // Rule o: "när Ni passerar in i banken (f o m ruta 44)": through square
    // 44, not backwards from square 1 onto 60 and 59.
    if (gratuity && (jump || forward))
        payGratuity(p);
}

void GameEngine::payGratuity(Player &p)
{
    const QJsonObject head = headlineEffect();
    const QList<int> dice = rollDice();
    int pips = 0;
    for (int d : dice)
        pips += d;
    // Rule o: "Dåliga tider" counts the lowest die only, "Goda tider" adds 5 000 kr.
    const bool lowestOnly = head.value(QStringLiteral("lowestDieOnly")).toBool() && !dice.isEmpty();
    if (lowestOnly)
        pips = *std::min_element(dice.cbegin(), dice.cend());
    const Money bonus = head.value(QStringLiteral("gratuityBonus")).toInteger();
    const Money amount = pips * m_rules.gratuityPerPip + bonus;
    emitEvent(QStringLiteral("gratuity"),
              {{QStringLiteral("player"), p.id},
               {QStringLiteral("dice"), toJsonArray(dice)},
               {QStringLiteral("amount"), amount},
               {QStringLiteral("bonus"), bonus},
               {QStringLiteral("lowestDieOnly"), lowestOnly}});
    bankPays(p, amount, QStringLiteral("gratuity"));
}

void GameEngine::moveTo(Player &p, int target, MoveDirection dir, const QString &reason, int depth)
{
    // A move to a named square goes all the way there, also past square 60
    // (Börstips "Fortsätt till ruta 26" from 40): rule x stops a throw on
    // square 1, not a card. The lap counts; no Börstips for passing square 1.
    const QList<int> path = m_board.pathTo(p.position, target, dir);
    movePlayer(p, path, dir == MoveDirection::Jump ? QStringLiteral("jump") : reason);
    resolveLanding(p, depth + 1);
}

bool GameEngine::inPrison(const Player &p) const
{
    return p.skipTurns > 0 && p.position == m_prisonSquare;
}

// Börstips "Fängelsefri" in hand: the next prison is avoided.
bool GameEngine::hasImmunity(const Player &p) const
{
    for (const QString &id : p.cards) {
        const Card *card = m_borstips.find(id);
        if (card && card->effect.value(QStringLiteral("type")).toString() == QLatin1StringView("prisonImmunity"))
            return true;
    }
    return false;
}

bool GameEngine::useImmunity(Player &p)
{
    // Börstips "Fängelsefri": kept in hand, used when going to prison.
    for (qsizetype i = 0; i < p.cards.size(); ++i) {
        // A copy: a reference into the list would dangle once it is removed.
        const QString id = p.cards.at(i);
        const Card *card = m_borstips.find(id);
        if (card && card->effect.value(QStringLiteral("type")).toString() == QLatin1StringView("prisonImmunity")) {
            p.cards.removeAt(i);
            m_borstips.release(id);
            emitEvent(QStringLiteral("prisonAvoided"), {{QStringLiteral("player"), p.id}, {QStringLiteral("card"), id}});
            return true;
        }
    }
    return false;
}

void GameEngine::sendToPrison(Player &p, int depth)
{
    p.prisonPending = false;
    if (useImmunity(p) || m_prisonSquare <= 0)
        return;
    moveTo(p, m_prisonSquare, MoveDirection::Jump, QStringLiteral("prison"), depth);
}

void GameEngine::resolveLanding(Player &p, int depth)
{
    if (depth > m_rules.maxMoveChain || m_state.phase == Phase::GameOver || p.bankrupt)
        return;
    const Square &sq = m_board.square(p.position);
    const bool isCurrent = p.id == m_state.currentPlayerId();
    emitEvent(QStringLiteral("landed"), {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}});

    // Börstips "Växel": repaid on square 50 once square 60 has been passed.
    if (sq.number == m_billSquare && p.billDue > 0) {
        const Money due = p.billDue;
        p.billDue = 0;
        transfer(p, nullptr, due, QStringLiteral("bill"), {{QStringLiteral("square"), sq.number}});
        if (p.bankrupt)
            return;
    }

    switch (sq.type) {
    case SquareType::Blank:
        break;
    case SquareType::Start:
        // Rule x: the Börstips is for coming round past square 60, not for
        // being sent back here (square 11).
        if (m_cameRound)
            drawCard(p, DeckType::Borstips, depth);
        break;
    case SquareType::Prison:
        if (!useImmunity(p)) {
            p.skipTurns = sq.skipTurns;
            p.prisonPending = false;
            emitEvent(QStringLiteral("imprisoned"), {{QStringLiteral("player"), p.id}, {QStringLiteral("turns"), p.skipTurns}});
        }
        break;
    case SquareType::GoToPrison:
        // Rule i: business first, prison when the turn ends.
        if (isCurrent) {
            p.prisonPending = true;
            // `immune`: a kept "Fängelsefri" will keep them out.
            emitEvent(QStringLiteral("prisonAfterBusiness"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("immune"), hasImmunity(p)}});
        } else {
            sendToPrison(p, depth);
        }
        break;
    case SquareType::Finanstidningen:
        drawCard(p, DeckType::Finanstidningen, depth);
        if (sq.thenMoveTo > 0 && p.position == sq.number)
            moveTo(p, sq.thenMoveTo, sq.direction, QStringLiteral("square"), depth);
        break;
    case SquareType::Borstips:
        drawCard(p, DeckType::Borstips, depth);
        break;
    case SquareType::ExtraThrow:
        if (isCurrent) {
            setPhase(Phase::AwaitRoll);
            emitEvent(QStringLiteral("extraThrow"), {{QStringLiteral("player"), p.id}});
        }
        break;
    case SquareType::MoveTo:
        moveTo(p, sq.target, sq.direction, QStringLiteral("square"), depth);
        break;
    case SquareType::Property:
        landOnProperty(p, sq, depth);
        break;
    case SquareType::Permit: {
        bool taken = false;
        for (const Player &o : m_state.players)
            taken = taken || (!o.bankrupt && o.permits.contains(sq.permit));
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
        payBankDividends(p);
        break;
    case SquareType::StockLevy: {
        Money levy = 0;
        for (const QString &id : std::as_const(purse(p).stocks)) {
            if (const StockType *st = m_securities.stock(id); st && (st->percent == 30 || st->percent == 40))
                levy += st->face * sq.percent / 100;
        }
        if (levy > 0)
            transfer(p, nullptr, levy, QStringLiteral("levy"), {{QStringLiteral("square"), sq.number}});
        break;
    }
    case SquareType::PayDividendToOthers:
        payDividendToOthers(p, sq.stockPercent, sq.percent, {{QStringLiteral("square"), sq.number}});
        break;
    case SquareType::FreeStock:
        // There is one free share ("Gratisaktie i Finanstidningen"); nothing
        // happens while another player holds it.
        if (const StockType *st = m_securities.freeStock(); st && !securityHeld(st->id)) {
            purse(p).stocks.append(st->id);
            emitEvent(QStringLiteral("stockReceived"), {{QStringLiteral("player"), p.id}, {QStringLiteral("stock"), st->id}});
        }
        break;
    case SquareType::FreeBond:
        // Likewise the free bond, number 1.
        if (const BondType *bt = m_securities.freeBond(); bt && !securityHeld(bt->id)) {
            purse(p).bonds.append(bt->id);
            emitEvent(QStringLiteral("bondReceived"), {{QStringLiteral("player"), p.id}, {QStringLiteral("bond"), bt->id}});
        }
        break;
    case SquareType::BondAuction:
        if (m_state.choices.isEmpty())
            startAuction(p);
        break;
    case SquareType::SmallBondDraw:
        // Rule t: the small draw; the player may buy a bond first.
        bondDraw(p, m_rules.smallDrawPrizes, QStringLiteral("small"), isCurrent);
        break;
    case SquareType::BankDay:
        bankDay(p);
        break;
    case SquareType::InheritedLot:
        landOnInheritedLot(p, sq);
        break;
    }
}

void GameEngine::landOnProperty(Player &p, const Square &sq, int depth)
{
    const Deed *deed = deedAt(sq.number);
    const PlayerId owner = m_state.ownerOf(sq.number);
    const QString kind = deed ? deed->kind : QString();
    const bool isCurrent = p.id == m_state.currentPlayerId();
    if (kind == QLatin1StringView("transport")) {
        landOnTraffic(p, *deed, owner, depth);
        return;
    }
    if (kind == QLatin1StringView("amusement")) {
        landOnAmusement(p, *deed, owner);
        return;
    }
    if (owner == NoPlayer) {
        // Everything else is bought from the bank (rule a); the Sports
        // cabin goes to the first player who lands on it (rule k).
        if (kind != QLatin1StringView("cabin") || !isCurrent)
            return;
        if (purse(p).cash >= sq.price) {
            m_state.pendingSquare = sq.number;
            setPhase(Phase::AwaitBuyDecision);
            emitEvent(QStringLiteral("buyOffered"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}, {QStringLiteral("price"), sq.price}});
        } else {
            emitEvent(QStringLiteral("cannotAfford"), {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}});
        }
        return;
    }
    if (owner == p.id) {
        // Rule k: the owner of the Sports cabin may go on to square 51.
        if (kind == QLatin1StringView("cabin") && deed->shortcutTo > 0 && isCurrent) {
            Choice c;
            c.kind = QStringLiteral("cabinShortcut");
            c.player = p.id;
            c.options = {QStringLiteral("go"), QStringLiteral("stay")};
            c.data = {{QStringLiteral("square"), deed->shortcutTo}, {QStringLiteral("depth"), depth}};
            pushChoice(c);
        }
        return;
    }
    if (m_state.mortgages.contains(sq.number)) {
        // Rule c: no rent on a mortgaged plot.
        emitEvent(QStringLiteral("noRentMortgaged"), {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}});
        return;
    }
    chargeRent(p, sq.number, owner);
}

void GameEngine::chargeRent(Player &p, int square, PlayerId owner)
{
    int discount = 0;
    const Money rent = rentFor(p, square, &discount);
    if (rent <= 0)
        return;
    emitEvent(QStringLiteral("rentDue"),
              {{QStringLiteral("player"), p.id},
               {QStringLiteral("owner"), owner},
               {QStringLiteral("square"), square},
               {QStringLiteral("rent"), rent},
               {QStringLiteral("discountPercent"), discount}});
    transfer(p, m_state.findPlayer(owner), rent, QStringLiteral("rent"), {{QStringLiteral("square"), square}});
}

void GameEngine::landOnTraffic(Player &p, const Deed &d, PlayerId owner, int depth)
{
    // Rule f: the owner decides whether a ticket is sold; on a place the bank
    // owns the player may buy one. The owner travels free.
    if (!d.ticket || (d.jumpTo == 0 && p.vehicle == d.id))
        return;
    if (headlineEffect().value(QStringLiteral("noTickets")).toBool()) {
        emitEvent(QStringLiteral("noTickets"), {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), d.square()}});
        return;
    }
    if (d.jumpTo == 0) {
        int used = 0;
        for (const Player &o : m_state.players)
            used += !o.bankrupt && o.vehicle == d.id ? 1 : 0;
        if (used >= m_rules.vehicles.value(d.id, 0)) {
            emitEvent(QStringLiteral("noVehicle"), {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), d.square()}});
            return;
        }
    }
    const Money full = owner == p.id ? 0 : (owner == NoPlayer ? d.ticket->plain : d.ticket->built).value_or(0);
    // Changing vehicle: pay the difference.
    const Money price = qMax<Money>(0, full - (p.vehicle.isEmpty() ? 0 : p.ticketPrice));
    Choice c;
    c.data = {{QStringLiteral("square"), d.square()},
              {QStringLiteral("price"), price},
              {QStringLiteral("fullPrice"), full},
              {QStringLiteral("owner"), owner},
              {QStringLiteral("buyer"), p.id},
              {QStringLiteral("change"), !p.vehicle.isEmpty()},
              {QStringLiteral("depth"), depth}};
    if (owner != NoPlayer && owner != p.id && p.vehicle.isEmpty()) {
        c.kind = QStringLiteral("sellTicket");
        c.player = owner;
        c.options = {QStringLiteral("sell"), QStringLiteral("refuse")};
    } else {
        c.kind = QStringLiteral("buyTicket");
        c.player = p.id;
        c.options = {kBuy, QStringLiteral("refuse")};
    }
    pushChoice(c);
}

void GameEngine::giveTicket(Player &p, const QJsonObject &data, bool forced)
{
    const int square = data.value(QStringLiteral("square")).toInt();
    const Deed *d = deedAt(square);
    if (!d)
        return;
    const Money price = data.value(QStringLiteral("price")).toInteger();
    const PlayerId owner = data.value(QStringLiteral("owner")).toInt(NoPlayer);
    Player *seller = owner != p.id ? m_state.findPlayer(owner) : nullptr;
    if (price > 0) {
        QJsonObject context{{QStringLiteral("square"), square}};
        if (forced)
            context.insert(QStringLiteral("forced"), true);
        transfer(p, seller && !seller->bankrupt ? seller : nullptr, price, QStringLiteral("ticket"), context);
    }
    if (p.bankrupt)
        return;
    emitEvent(QStringLiteral("ticketBought"),
              {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), square}, {QStringLiteral("price"), price}});
    if (d->jumpTo > 0) {
        // The Airport: straight to the bank.
        p.vehicle.clear();
        p.ticketPrice = 0;
        moveTo(p, d->jumpTo, MoveDirection::Jump, QStringLiteral("ticket"), data.value(QStringLiteral("depth")).toInt());
        return;
    }
    p.vehicle = d->id;
    p.ticketPrice = data.value(QStringLiteral("fullPrice")).toInteger();
}

void GameEngine::landOnAmusement(Player &p, const Deed &d, PlayerId owner)
{
    // Rule g: when anyone stops there, the owner too ("då någon stannar"),
    // every player except the owner pays entrance; the money waits on the
    // place until the owner stops there, and takes it all then.
    const int square = d.square();
    const Money fee = d.entrance ? (owner == NoPlayer ? d.entrance->plain : d.entrance->built).value_or(0) : 0;
    if (fee <= 0) {
        if (owner == p.id)
            collectPool(p, square);
        return;
    }
    emitEvent(QStringLiteral("entranceCharged"),
              {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), square}, {QStringLiteral("fee"), fee}});
    for (Player &o : m_state.players) {
        if (o.bankrupt || o.id == owner)
            continue;
        const Money paid = transfer(o, nullptr, fee, QStringLiteral("entrance"), {{QStringLiteral("square"), square}});
        if (paid > 0)
            m_state.pools[square] += paid;
        if (m_state.phase == Phase::GameOver)
            return;
    }
    if (owner == p.id)
        collectPool(p, square);
}

void GameEngine::collectPool(Player &p, int square)
{
    const Money pool = m_state.pools.take(square);
    if (pool <= 0)
        return;
    purse(p).cash += pool;
    emitEvent(QStringLiteral("poolCollected"),
              {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), square}, {QStringLiteral("amount"), pool}});
}

void GameEngine::landOnInheritedLot(Player &p, const Square &sq)
{
    // Rule j: free to the first player to stop; the owner pays inheritance tax.
    const Deed *d = deedAt(sq.number);
    const PlayerId owner = m_state.ownerOf(sq.number);
    if (owner == NoPlayer) {
        m_state.owners.insert(sq.number, p.id);
        emitEvent(QStringLiteral("inheritedLotReceived"), {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), sq.number}});
    } else if (owner == p.id) {
        if (d && d->inheritanceTax > 0)
            transfer(p, nullptr, d->inheritanceTax, QStringLiteral("inheritanceTax"), {{QStringLiteral("square"), sq.number}});
    } else {
        chargeRent(p, sq.number, owner);
    }
}

void GameEngine::bankDay(Player &p)
{
    // Square 60 (rule p): interest on deposits (rule m), dividends, one bond.
    // With "Goda tider" face up it applies to every player.
    const bool forAll = headlineEffect().value(QStringLiteral("bankDayForAll")).toBool();
    QList<Player *> who;
    const int n = static_cast<int>(m_state.players.size());
    const int start = static_cast<int>(m_state.order.size() == static_cast<qsizetype>(m_state.players.size()) ? m_state.order.indexOf(p.id) : p.id);
    for (int i = 0; i < (forAll ? n : 1); ++i) {
        Player &o = m_state.players[static_cast<std::size_t>(m_state.playerAt(start + i))];
        if (!o.bankrupt)
            who.append(&o);
    }
    if (forAll)
        emitEvent(QStringLiteral("bankDayForAll"), {{QStringLiteral("player"), p.id}});
    for (Player *o : who) {
        if (o->deposit > 0)
            bankPays(*o, o->deposit * m_rules.interestPercent / 100, QStringLiteral("interest"));
        // The cartel's shares pay once, to the director.
        if (!forAll || !cartelMemberOnly(*o))
            payBankDividends(*o);
        if (m_state.phase == Phase::GameOver)
            return;
    }
    // In a cartel only the director buys.
    if (forAll)
        who.removeIf([this](const Player *o) { return cartelMemberOnly(*o); });
    const bool isCurrent = p.id == m_state.currentPlayerId();
    if (!forAll) {
        if (isCurrent)
            m_state.bondPurchase = true;
        return;
    }
    // One bond each; if the bank has too few, the ones left are auctioned.
    int left = 0;
    for (const BondType &bt : m_securities.bonds)
        left += !bt.free && !securityHeld(bt.id) ? 1 : 0;
    if (left >= who.size()) {
        if (isCurrent)
            m_state.bondPurchase = true;
        for (Player *o : who) {
            if (o == &p && isCurrent)
                continue;
            // Picked by number among the bank's bonds, as at the bank window.
            const QStringList bonds = bankBonds();
            Money price = 0;
            for (const QString &id : bonds)
                price = qMax(price, m_securities.bond(id)->face);
            Choice c;
            c.kind = QStringLiteral("buyBond");
            c.player = o->id;
            c.options = bonds;
            c.options.append(QStringLiteral("skip"));
            c.data = {{QStringLiteral("price"), price}, {QStringLiteral("numbers"), bondNumbers(bonds)}};
            pushChoice(c);
        }
    } else if (left > 0 && m_state.choices.isEmpty()) {
        m_state.auctionsLeft = left - 1;
        startAuction(p);
    }
}

QStringList GameEngine::bankBonds() const
{
    QList<const BondType *> bonds;
    for (const BondType &bt : m_securities.bonds) {
        if (!bt.free && !securityHeld(bt.id))
            bonds.append(&bt);
    }
    std::sort(bonds.begin(), bonds.end(), [](const BondType *a, const BondType *b) { return a->number < b->number; });
    QStringList ids;
    for (const BondType *bt : std::as_const(bonds))
        ids.append(bt->id);
    return ids;
}

QJsonObject GameEngine::bondNumbers(const QStringList &ids) const
{
    QJsonObject numbers;
    for (const QString &id : ids) {
        if (const BondType *bt = m_securities.bond(id))
            numbers.insert(id, bt->number);
    }
    return numbers;
}

// --- Cards -----------------------------------------------------------------

QJsonObject GameEngine::headlineEffect() const
{
    if (m_state.headline.isEmpty())
        return {};
    const Card *c = m_finanstidningen.find(m_state.headline);
    return c ? c->effect : QJsonObject();
}

bool GameEngine::exempt(const Player &p, const QJsonObject &effect) const
{
    for (const QJsonValue &v : effect.value(QStringLiteral("exemptPermits")).toArray()) {
        if (p.permits.contains(v.toString()))
            return true;
    }
    return false;
}

void GameEngine::drawCard(Player &p, DeckType deckType, int depth)
{
    if (deckType == DeckType::Finanstidningen && m_noFinanstidningen) {
        emitEvent(QStringLiteral("cardSkipped"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("deck"), toString(deckType)}, {QStringLiteral("reason"), QStringLiteral("card")}});
        return;
    }
    if (m_rules.lapBeforeCards && p.laps == 0) {
        emitEvent(QStringLiteral("cardSkipped"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("deck"), toString(deckType)}, {QStringLiteral("reason"), QStringLiteral("firstLap")}});
        return;
    }
    Deck &deck = deckType == DeckType::Finanstidningen ? m_finanstidningen : m_borstips;
    const std::optional<Card> card = deck.draw();
    if (!card)
        return;
    // Rule d: a headline that stays face up applies until the next one is taken.
    if (deckType == DeckType::Finanstidningen) {
        if (!m_state.headline.isEmpty())
            emitEvent(QStringLiteral("headlineEnded"), {{QStringLiteral("card"), m_state.headline}});
        m_state.headline = card->staysFaceUp ? card->id : QString();
    }
    emitEvent(QStringLiteral("cardDrawn"),
              {{QStringLiteral("player"), p.id},
               {QStringLiteral("deck"), toString(deckType)},
               {QStringLiteral("card"), card->id},
               {QStringLiteral("staysFaceUp"), card->staysFaceUp},
               // For clients without the card in their own data: the
               // original's Swedish and English (clients look the card up
               // by id in their language).
               {QStringLiteral("titleSv"), card->title.in(u"sv")},
               {QStringLiteral("titleEn"), card->title.in(u"en")},
               {QStringLiteral("textSv"), card->text.in(u"sv")},
               {QStringLiteral("textEn"), card->text.in(u"en")}});
    applyCardEffect(p, *card, depth);
}

QMap<QString, int> GameEngine::buildingsOf(const Player &p) const
{
    QMap<QString, int> count;
    for (auto it = m_state.buildings.cbegin(); it != m_state.buildings.cend(); ++it) {
        if (it.value() <= 0 || m_state.ownerOf(it.key()) != p.id)
            continue;
        if (const Deed *d = deedAt(it.key()); d && !d->building.isEmpty())
            ++count[d->building];
    }
    return count;
}

Money GameEngine::buildingCharge(const Player &p, const QJsonObject &e) const
{
    const QMap<QString, int> count = buildingsOf(p);
    return count.value(QStringLiteral("house")) * e.value(QStringLiteral("perHouse")).toInteger()
        + count.value(QStringLiteral("shop")) * e.value(QStringLiteral("perShop")).toInteger()
        + count.value(QStringLiteral("factory")) * e.value(QStringLiteral("perFactory")).toInteger();
}

void GameEngine::applyCardEffect(Player &p, const Card &card, int depth)
{
    const QJsonObject &e = card.effect;
    const QString type = e.value(QStringLiteral("type")).toString();
    const Money amount = e.value(QStringLiteral("amount")).toInteger();
    const QString reason = QStringLiteral("card");
    const QJsonObject cardContext{{QStringLiteral("deck"), toString(card.deck)}};
    const bool isCurrent = p.id == m_state.currentPlayerId();
    const int n = static_cast<int>(m_state.players.size());
    // Where the drawer sits in the order of play.
    const int self = static_cast<int>(m_state.order.size() == static_cast<qsizetype>(m_state.players.size()) ? m_state.order.indexOf(p.id) : p.id);
    auto is = [&type](const char *t) { return type == QLatin1StringView(t); };

    if (is("cash")) {
        changeCash(p, amount, reason, cardContext);
    } else if (is("cashAll")) {
        for (Player &o : m_state.players) {
            if (!o.bankrupt)
                changeCash(o, amount, reason, cardContext);
        }
    } else if (is("collectFromEach")) {
        for (Player &o : m_state.players) {
            if (o.id != p.id && !o.bankrupt)
                transfer(o, &p, amount, reason, cardContext);
        }
    } else if (is("payEach")) {
        for (Player &o : m_state.players) {
            if (o.id != p.id && !o.bankrupt)
                transfer(p, &o, amount, reason, cardContext);
        }
    } else if (is("moveTo")) {
        moveTo(p, e.value(QStringLiteral("target")).toInt(1),
               moveDirectionFromString(e.value(QStringLiteral("direction")).toString(QStringLiteral("forward"))),
               reason, depth);
    } else if (is("skipTurns")) {
        p.skipTurns += e.value(QStringLiteral("turns")).toInt(1);
    } else if (is("bondDraw")) {
        // Rule t: the great draw; the player who took the card may buy a
        // bond first.
        QList<Money> prizes;
        for (const QJsonValue &v : e.value(QStringLiteral("prizes")).toArray())
            prizes.append(v.toInteger());
        bondDraw(p, prizes, QStringLiteral("great"), isCurrent && e.value(QStringLiteral("mayBuyBond")).toBool(true));
    } else if (is("stockPrices") || is("goodTimes") || is("badTimes") || is("buildStop") || is("buyStop")) {
        // Headlines that lie face up: see headlineEffect().
    } else if (is("payShareOfCash")) {
        // "Penningvärdet minskar" and "Inflation": everyone pays half to the bank.
        const int percent = e.value(QStringLiteral("percent")).toInt();
        const bool withDeposit = e.value(QStringLiteral("includeDeposit")).toBool();
        for (Player &o : m_state.players) {
            if (o.bankrupt)
                continue;
            const Money fromCash = qMax<Money>(0, o.cash) * percent / 100;
            const Money fromDeposit = withDeposit ? o.deposit * percent / 100 : 0;
            o.cash -= fromCash;
            o.deposit -= fromDeposit;
            emitEvent(QStringLiteral("shareOfCashPaid"),
                      {{QStringLiteral("player"), o.id}, {QStringLiteral("cash"), fromCash}, {QStringLiteral("deposit"), fromDeposit}});
        }
    } else if (is("propertyTax")) {
        // "Fastighetsskatt": owners of buildings go to square 50 (gratuity as
        // usual) and pay per building. Prisoners stay in prison but pay.
        const int target = e.value(QStringLiteral("moveTo")).toInt();
        for (int i = 0; i < n && m_state.phase != Phase::GameOver; ++i) {
            Player &o = m_state.players[static_cast<std::size_t>(m_state.playerAt(self + i))];
            if (o.bankrupt)
                continue;
            const Money tax = buildingCharge(o, e);
            if (tax <= 0)
                continue;
            if (target > 0 && !inPrison(o) && o.position != target)
                movePlayer(o, {target}, QStringLiteral("jump"));
            emitEvent(QStringLiteral("propertyTax"), {{QStringLiteral("player"), o.id}, {QStringLiteral("amount"), tax}});
            transfer(o, nullptr, tax, QStringLiteral("propertyTax"), cardContext);
        }
    } else if (is("discardTop")) {
        const DeckType which = deckTypeFromString(e.value(QStringLiteral("deck")).toString());
        // "Tag översta kortet i Finanstidningen och lägg det underst": the
        // headline lying face up is the top card; it ends (decided by the
        // owner of the game). It is already the deck's bottom card, as drawn.
        if (which == DeckType::Finanstidningen && !m_state.headline.isEmpty()) {
            emitEvent(QStringLiteral("headlineEnded"), {{QStringLiteral("card"), m_state.headline}});
            m_state.headline.clear();
            return;
        }
        (which == DeckType::Finanstidningen ? m_finanstidningen : m_borstips).draw();
        emitEvent(QStringLiteral("cardDiscarded"), {{QStringLiteral("player"), p.id}, {QStringLiteral("deck"), toString(which)}});
    } else if (is("shuffleStep")) {
        // "Alla ett steg": the opponents move one step each, in turn, then the
        // drawer moves three steps either way: they must move, not stay
        // (decided by the owner of the game). No Finanstidningen for anyone.
        const bool noPaper = e.value(QStringLiteral("noFinanstidningen")).toBool();
        for (int i = 1; i < n && m_state.phase != Phase::GameOver; ++i) {
            Player &o = m_state.players[static_cast<std::size_t>(m_state.playerAt(self + i))];
            if (o.bankrupt || inPrison(o))
                continue;
            m_noFinanstidningen = noPaper;
            walk(o, e.value(QStringLiteral("othersSteps")).toInt(1), depth + 1, false, reason);
            m_noFinanstidningen = false;
        }
        pushMoveDirection(p, e.value(QStringLiteral("selfSteps")).toInt(3), noPaper, false, depth);
    } else if (is("moveSteps")) {
        // Börstips "Två steg": "vilket Ni behagar", so staying is allowed.
        pushMoveDirection(p, e.value(QStringLiteral("steps")).toInt(2), false, true, depth);
    } else if (is("dividend")) {
        const int only = e.value(QStringLiteral("onlyOnSquare")).toInt();
        if (only == 0 || p.position == only)
            payBankDividends(p, intList(e.value(QStringLiteral("exceptPercents"))),
                             e.value(QStringLiteral("returnFreeShare")).toBool());
    } else if (is("payDividendToOthers")) {
        payDividendToOthers(p, e.value(QStringLiteral("stockPercent")).toInt(), e.value(QStringLiteral("percent")).toInt(), cardContext);
    } else if (is("payPerStock")) {
        const QJsonObject byPercent = e.value(QStringLiteral("byPercent")).toObject();
        Money total = 0;
        for (const QString &id : std::as_const(purse(p).stocks)) {
            const StockType *st = m_securities.stock(id);
            if (st && !(st->free && e.value(QStringLiteral("exceptFree")).toBool()))
                total += byPercent.value(QString::number(st->percent)).toInteger();
        }
        if (total > 0)
            transfer(p, nullptr, total, QStringLiteral("stockLosses"), cardContext);
    } else if (is("forfeitStocks")) {
        const QList<int> percents = intList(e.value(QStringLiteral("percents")));
        QJsonArray lost;
        QStringList &stocks = purse(p).stocks;
        for (qsizetype i = stocks.size() - 1; i >= 0; --i) {
            const StockType *st = m_securities.stock(stocks.at(i));
            if (st && !st->free && percents.contains(st->percent))
                lost.append(stocks.takeAt(i));
        }
        if (!lost.isEmpty())
            emitEvent(QStringLiteral("stocksForfeited"), {{QStringLiteral("player"), p.id}, {QStringLiteral("stocks"), lost}});
    } else if (is("passInheritedLot")) {
        // To the nearest player on the left: the next in turn.
        const int lot = m_board.firstOfType(SquareType::InheritedLot);
        if (lot > 0 && m_state.ownerOf(lot) == p.id) {
            for (int i = 1; i < n; ++i) {
                const Player &o = m_state.players[static_cast<std::size_t>(m_state.playerAt(self + i))];
                if (o.bankrupt)
                    continue;
                m_state.owners.insert(lot, o.id);
                emitEvent(QStringLiteral("inheritedLotPassed"),
                          {{QStringLiteral("player"), p.id}, {QStringLiteral("to"), o.id}, {QStringLiteral("square"), lot}});
                break;
            }
        }
    } else if (is("prisonImmunity")) {
        p.cards.append(card.id);
        m_borstips.hold(card.id);
        emitEvent(QStringLiteral("cardKept"), {{QStringLiteral("player"), p.id}, {QStringLiteral("card"), card.id}});
    } else if (is("arrest")) {
        if (useImmunity(p))
            return;
        const Money bail = e.value(QStringLiteral("bail")).toInteger();
        if (canRaise(p, bail)) {
            Choice c;
            c.kind = QStringLiteral("bail");
            c.player = p.id;
            c.options = {QStringLiteral("pay"), QStringLiteral("prison")};
            c.data = {{QStringLiteral("bail"), bail}, {QStringLiteral("depth"), depth}};
            pushChoice(c);
        } else {
            sendToPrison(p, depth);
        }
    } else if (is("moveToOwnPlot")) {
        QStringList kinds;
        for (const QJsonValue &v : e.value(QStringLiteral("kinds")).toArray())
            kinds.append(v.toString());
        QStringList squares;
        for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
            const Deed *d = deedAt(it.key());
            if (it.value() == p.id && d && kinds.contains(d->kind))
                squares.append(QString::number(it.key()));
        }
        if (squares.size() == 1) {
            moveTo(p, squares.first().toInt(), MoveDirection::Jump, reason, depth);
        } else if (squares.size() > 1) {
            Choice c;
            c.kind = QStringLiteral("ownPlot");
            c.player = p.id;
            c.options = squares;
            c.data = {{QStringLiteral("depth"), depth}};
            pushChoice(c);
        }
    } else if (is("moveToOwnedOrExtraThrow")) {
        const int square = e.value(QStringLiteral("square")).toInt();
        if (m_state.ownerOf(square) == p.id) {
            moveTo(p, square, MoveDirection::Forward, reason, depth);
        } else if (isCurrent) {
            setPhase(Phase::AwaitRoll);
            emitEvent(QStringLiteral("extraThrow"), {{QStringLiteral("player"), p.id}});
        }
    } else if (is("collectAmusementPools")) {
        bool owns = false;
        for (int square : intList(e.value(QStringLiteral("squares")))) {
            if (m_state.ownerOf(square) == p.id) {
                owns = true;
                collectPool(p, square);
            }
        }
        if (!owns)
            walk(p, e.value(QStringLiteral("otherwiseSteps")).toInt(), depth + 1, false, reason);
    } else if (is("loseBuildings")) {
        if (p.position != e.value(QStringLiteral("onlyOnSquare")).toInt())
            return;
        const QString building = e.value(QStringLiteral("building")).toString();
        QJsonArray lost;
        for (auto it = m_state.buildings.begin(); it != m_state.buildings.end();) {
            const Deed *d = deedAt(it.key());
            if (m_state.ownerOf(it.key()) == p.id && d && d->building == building) {
                lost.append(it.key());
                it = m_state.buildings.erase(it);
            } else {
                ++it;
            }
        }
        if (!lost.isEmpty())
            emitEvent(QStringLiteral("buildingsLost"), {{QStringLiteral("player"), p.id}, {QStringLiteral("squares"), lost}});
    } else if (is("repairs")) {
        if (const Money cost = buildingCharge(p, e); cost > 0)
            transfer(p, nullptr, cost, QStringLiteral("repairs"), cardContext);
    } else if (is("freeBondWins")) {
        // Börstips "Gratisobligationen": a win for the drawer if theirs,
        // otherwise the drawer pays its owner. The bond goes back to the bank.
        const QString bond = e.value(QStringLiteral("bond")).toString();
        Player *holder = nullptr;
        for (Player &o : m_state.players) {
            if (!o.bankrupt && o.bonds.contains(bond))
                holder = &o;
        }
        if (!holder)
            return;
        holder->bonds.removeOne(bond);
        emitEvent(QStringLiteral("freeBondWon"), {{QStringLiteral("player"), p.id}, {QStringLiteral("holder"), holder->id}, {QStringLiteral("bond"), bond}});
        if (holder == &purse(p))
            bankPays(p, e.value(QStringLiteral("prize")).toInteger(), QStringLiteral("bondPrize"), cardContext);
        else
            transfer(p, holder, e.value(QStringLiteral("otherwisePayOwner")).toInteger(), QStringLiteral("freeBond"), cardContext);
    } else if (is("bill")) {
        p.bill += amount;
        emitEvent(QStringLiteral("billGranted"), {{QStringLiteral("player"), p.id}, {QStringLiteral("amount"), amount}});
        changeCash(p, amount, QStringLiteral("bill"), cardContext);
    } else if (!type.isEmpty() && type != QLatin1StringView("none")) {
        emitEvent(QStringLiteral("ruleNotImplemented"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("card"), card.id}, {QStringLiteral("rule"), type}});
    }
}

void GameEngine::pushMoveDirection(Player &p, int steps, bool noFinanstidningen, bool mayStay, int depth)
{
    Choice c;
    c.kind = QStringLiteral("moveDirection");
    c.player = p.id;
    c.options = {QStringLiteral("forward"), QStringLiteral("back")};
    if (mayStay)
        c.options.append(QStringLiteral("stay"));
    c.data = {{QStringLiteral("steps"), steps},
              {QStringLiteral("noFinanstidningen"), noFinanstidningen},
              {QStringLiteral("depth"), depth}};
    pushChoice(c);
}

bool GameEngine::securityHeld(const QString &id) const
{
    for (const Player &o : m_state.players) {
        if (!o.bankrupt && (o.stocks.contains(id) || o.bonds.contains(id)))
            return true;
    }
    return false;
}

// --- Money -----------------------------------------------------------------

void GameEngine::changeCash(Player &p, Money delta, const QString &reason, const QJsonObject &context)
{
    if (delta == 0 || p.bankrupt)
        return;
    // A cartel member's money is the cartel's, kept by the director.
    Player &w = purse(p);
    Money paid = 0;
    if (delta < 0) {
        paid = collect(w, -delta, reason, NoPlayer);
        w.cash -= paid;
    } else {
        w.cash += delta;
    }
    QJsonObject ev = context;
    ev.insert(QStringLiteral("player"), p.id);
    ev.insert(QStringLiteral("delta"), delta < 0 ? -paid : delta);
    ev.insert(QStringLiteral("cash"), w.cash);
    ev.insert(QStringLiteral("reason"), reason);
    emitEvent(QStringLiteral("cashChanged"), ev);
    if (delta < 0 && paid < -delta)
        declareBankrupt(w);
}

bool GameEngine::bankPays(Player &p, Money amount, const QString &reason, const QJsonObject &context)
{
    if (amount <= 0 || p.bankrupt)
        return false;
    // Rule i: no income from the bank in prison.
    if (inPrison(p)) {
        emitEvent(QStringLiteral("noBankIncome"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("amount"), amount}, {QStringLiteral("reason"), reason}});
        return false;
    }
    changeCash(p, amount, reason, context);
    return true;
}

Money GameEngine::transfer(Player &from, Player *to, Money amount, const QString &reason, const QJsonObject &context)
{
    if (amount <= 0 || from.bankrupt)
        return 0;
    // Between members of the cartel no money changes hands.
    Player &payer = purse(from);
    Player *payee = to ? &purse(*to) : nullptr;
    if (payee == &payer)
        return amount;
    // Rule u: a creditor gets what the debtor has, no more; a debtor who
    // cannot pay goes bankrupt, and the deposit, which could not be taken
    // out here (rule b), goes to the creditor with the rest.
    Money paid = collect(payer, amount, reason, to ? to->id : NoPlayer);
    payer.cash -= paid;
    const bool short_ = paid < amount;
    if (short_) {
        const Money fromDeposit = qMin(payer.deposit, amount - paid);
        payer.deposit -= fromDeposit;
        paid += fromDeposit;
    }
    if (payee)
        payee->cash += paid;
    QJsonObject ev = context;
    ev.insert(QStringLiteral("from"), from.id);
    ev.insert(QStringLiteral("to"), to ? to->id : NoPlayer);
    ev.insert(QStringLiteral("amount"), paid);
    ev.insert(QStringLiteral("reason"), reason);
    if (short_)
        ev.insert(QStringLiteral("owed"), amount);
    emitEvent(QStringLiteral("cashTransferred"), ev);
    if (short_)
        declareBankrupt(payer);
    return paid;
}

Money GameEngine::collect(Player &p, Money amount, const QString &reason, PlayerId to)
{
    if (p.cash >= amount)
        return amount;
    useReserves(p, amount);
    if (p.cash >= amount)
        return amount;
    const QList<Offer> plan = raisePlan(p, amount);
    Money raised = 0;
    for (const Offer &o : plan)
        raised += o.price;
    // A player who settles their own debts pays in full and owes the rest,
    // when loans and sales can cover it.
    if (m_ownDebts.contains(p.id) && p.cash + raised >= amount) {
        if (!m_state.debtOf(p.id)) {
            Debt d;
            d.player = p.id;
            d.reason = reason;
            d.to = to;
            m_state.debts.append(d);
            emitEvent(QStringLiteral("inDebt"), {{QStringLiteral("player"), p.id},
                                                 {QStringLiteral("short"), amount - p.cash},
                                                 {QStringLiteral("reason"), reason},
                                                 {QStringLiteral("to"), to}});
        }
        return amount;
    }
    applyRaisePlan(p, plan, amount);
    return qBound(Money(0), p.cash, amount);
}

void GameEngine::useReserves(Player &p, Money amount)
{
    // A cartel's debts may also be paid from the director's salary.
    if (m_state.cartel.director == p.id && m_state.cartel.salary > 0) {
        const Money use = qMin(m_state.cartel.salary, amount - p.cash);
        m_state.cartel.salary -= use;
        p.cash += use;
    }
    // The deposit first, but only where it may be withdrawn (rule b): in
    // the bank or the branch, on the player's own turn, a lap after it was
    // made. All of it taken out brings the interest (rule m).
    const bool mayWithdraw = p.deposit > 0 && p.id == m_state.currentPlayerId() && !m_state.cartel.has(p.id)
        && m_rules.isBuySquare(p.position) && (p.depositLap < 0 || p.laps > p.depositLap);
    if (mayWithdraw && p.cash < amount) {
        const Money use = qMin(p.deposit, amount - p.cash);
        const Money interest = use == p.deposit ? use * m_rules.interestPercent / 100 : 0;
        p.deposit -= use;
        p.cash += use + interest;
        emitEvent(QStringLiteral("withdrew"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("amount"), use}, {QStringLiteral("interest"), interest}});
    }
}

QList<Offer> GameEngine::raisePlan(const Player &p, Money amount, int keep) const
{
    QList<Offer> plan;
    Money cash = p.cash;
    QMap<int, Money> mortgages = m_state.mortgages;
    // Mortgages first (rule c), which can be redeemed later, smallest first.
    while (cash < amount) {
        int square = 0;
        Money best = 0;
        for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
            if (!samePurse(it.value(), p.id) || mortgages.contains(it.key()))
                continue;
            const Money v = loanValue(it.key());
            if (v > 0 && (best == 0 || v < best)) {
                best = v;
                square = it.key();
            }
        }
        if (best == 0)
            break;
        mortgages.insert(square, best);
        cash += best;
        Offer o;
        o.kind = QStringLiteral("mortgage");
        o.square = square;
        o.price = best;
        plan.append(o);
    }
    // Then the bank buys back what it buys back (rule b), smallest sale first.
    QList<int> sold;
    QStringList stocks = p.stocks;
    while (cash < amount) {
        int square = 0;
        QString stock;
        Money best = 0;
        for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
            if (!samePurse(it.value(), p.id) || sold.contains(it.key()) || it.key() == keep)
                continue;
            const Money v = saleValue(it.key()) - mortgages.value(it.key(), 0);
            if (v > 0 && (best == 0 || v < best)) {
                best = v;
                square = it.key();
                stock.clear();
            }
        }
        for (const QString &id : std::as_const(stocks)) {
            const StockType *st = m_securities.stock(id);
            const Money v = st ? stockBuyBack(*st) : 0;
            if (v > 0 && (best == 0 || v < best)) {
                best = v;
                square = 0;
                stock = id;
            }
        }
        if (best == 0)
            break;
        Offer o;
        o.kind = square ? QStringLiteral("sellPlot") : QStringLiteral("sellStock");
        o.square = square;
        o.stock = stock;
        o.price = best;
        plan.append(o);
        if (square)
            sold.append(square);
        else
            stocks.removeOne(stock);
        cash += best;
    }
    return plan;
}

bool GameEngine::canRaise(const Player &p, Money amount) const
{
    // Rule b: in cash, or with loans and sales to the bank.
    const Player &payer = purse(p);
    if (payer.cash >= amount)
        return true;
    if (cartelMemberOnly(p))
        return false;
    Money cash = payer.cash;
    for (const Offer &o : raisePlan(payer, amount))
        cash += o.price;
    return cash >= amount;
}

void GameEngine::applyRaisePlan(Player &p, const QList<Offer> &plan, Money amount)
{
    for (const Offer &o : plan) {
        if (p.cash >= amount || p.bankrupt)
            break;
        if (o.kind == QLatin1StringView("mortgage")) {
            m_state.mortgages.insert(o.square, o.price);
            p.cash += o.price;
            emitEvent(QStringLiteral("mortgaged"),
                      {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), o.square}, {QStringLiteral("amount"), o.price}});
        } else {
            sellToBank(p, o.square, o.stock, o.price);
        }
    }
}

void GameEngine::setSettlesOwnDebts(PlayerId id, bool on)
{
    if (on) {
        m_ownDebts.insert(id);
        return;
    }
    m_ownDebts.remove(id);
    // A debt nobody will settle now: settled as the engine suggests.
    Player *p = m_state.findPlayer(id);
    if (!p || !m_state.debtOf(id))
        return;
    applyRaisePlan(*p, raisePlan(*p, 0), 0);
    settleDebts();
    afterCommand();
    refreshOffers();
    emit stateChanged();
}

bool GameEngine::settleDebts()
{
    bool changed = false;
    for (qsizetype i = m_state.debts.size() - 1; i >= 0; --i) {
        Player *p = m_state.findPlayer(m_state.debts.at(i).player);
        if (p && !p->bankrupt && p->cash < 0) {
            // Prices can fall meanwhile: a debt loans and sales no longer cover.
            Money raised = 0;
            for (const Offer &o : raisePlan(*p, 0))
                raised += o.price;
            if (p->cash + raised >= 0)
                continue;
            applyRaisePlan(*p, raisePlan(*p, 0), 0);
            declareBankrupt(*p);
        }
        if (p && !p->bankrupt)
            emitEvent(QStringLiteral("debtSettled"), {{QStringLiteral("player"), p->id}});
        m_state.debts.removeAt(i);
        changed = true;
    }
    return changed;
}

GameEngine::Result GameEngine::settleDebt(const Command &cmd)
{
    Player *p = m_state.findPlayer(cmd.player);
    if (!p || !m_state.debtOf(cmd.player))
        return Result::fail(QStringLiteral("You have no debt"));
    applyRaisePlan(*p, raisePlan(*p, 0), 0);
    settleDebts();
    afterCommand();
    refreshOffers();
    emit stateChanged();
    return {};
}

void GameEngine::sellToBank(Player &p, int square, const QString &stock, Money amount, bool compulsory)
{
    QJsonObject ev{{QStringLiteral("player"), p.id}, {QStringLiteral("amount"), amount}};
    if (compulsory)
        ev.insert(QStringLiteral("compulsory"), true);
    if (square) {
        // The loan, if any, is repaid out of the price (amount is net).
        m_state.owners.remove(square);
        m_state.buildings.remove(square);
        m_state.mortgages.remove(square);
        ev.insert(QStringLiteral("square"), square);
    } else {
        purse(p).stocks.removeOne(stock);
        ev.insert(QStringLiteral("stock"), stock);
    }
    purse(p).cash += amount;
    emitEvent(QStringLiteral("soldToBank"), ev);
    // Rule g: the owner takes the entrance money of a place the bank buys back.
    if (square)
        collectPool(p, square);
    checkGroup();
}

Money GameEngine::mortgageValue(int square) const
{
    // Rule n: house and shop plots, and houses. A shop itself adds nothing.
    const Deed *d = deedAt(square);
    if (!d || !d->loan)
        return 0;
    const bool built = m_state.buildings.value(square, 0) > 0;
    if (built && d->loan->built)
        return *d->loan->built;
    return d->loan->plain.value_or(0);
}

Money GameEngine::loanValue(int square) const
{
    // House rule: what is bought cannot pay for the next purchase in the
    // same turn, nor a house for itself.
    if (m_state.boughtThisTurn.contains(square))
        return 0;
    if (m_state.builtThisTurn.contains(square)) {
        const Deed *d = deedAt(square);
        return d && d->loan ? d->loan->plain.value_or(0) : 0;
    }
    return mortgageValue(square);
}

void GameEngine::payBankDividends(Player &p, const QList<int> &exceptPercents, bool returnFreeShare)
{
    // "Dåliga tider": the bank pays no dividends.
    if (headlineEffect().value(QStringLiteral("noDividends")).toBool()) {
        emitEvent(QStringLiteral("noDividends"), {{QStringLiteral("player"), p.id}});
        return;
    }
    Money total = 0;
    QStringList &stocks = purse(p).stocks;
    for (const QString &id : std::as_const(stocks)) {
        const StockType *st = m_securities.stock(id);
        if (st && !exceptPercents.contains(st->percent))
            total += st->dividend;
    }
    bankPays(p, total, QStringLiteral("dividend"));
    // The free share goes back after the bank has paid its dividend.
    if (const StockType *free = m_securities.freeStock(); returnFreeShare && free && stocks.removeOne(free->id))
        emitEvent(QStringLiteral("stockReturned"), {{QStringLiteral("player"), p.id}, {QStringLiteral("stock"), free->id}});
}

void GameEngine::payDividendToOthers(Player &p, int stockPercent, int percent, const QJsonObject &context)
{
    for (Player &other : m_state.players) {
        if (other.id == p.id || other.bankrupt)
            continue;
        const Money amount = stockDividend(other, stockPercent, percent);
        if (amount > 0)
            transfer(p, &other, amount, QStringLiteral("dividend"), context);
        if (p.bankrupt)
            return;
    }
}

void GameEngine::bondDraw(Player &p, const QList<Money> &prizes, const QString &kind, bool mayBuy)
{
    // Rule t: "in both cases the player may buy a bond". The rule does not
    // say when; it is bought before the dice are thrown, so that it takes
    // part in the draw. The player picks it by number, among those the bank
    // has and the player can pay for.
    Choice c;
    c.kind = QStringLiteral("drawBond");
    c.player = p.id;
    Money price = 0;
    if (mayBuy && !cartelMemberOnly(p)) {
        for (const BondType &bt : m_securities.bonds) {
            if (bt.free || securityHeld(bt.id) || !canRaise(p, bt.face))
                continue;
            c.options.append(bt.id);
            price = qMax(price, bt.face);
        }
    }
    if (c.options.isEmpty()) {
        runBondDraw(prizes, kind);
        return;
    }
    const QJsonObject numbers = bondNumbers(c.options);
    c.options.append(QStringLiteral("skip"));
    QJsonArray prizeList;
    for (const Money m : prizes)
        prizeList.append(m);
    c.data = {{QStringLiteral("draw"), kind}, {QStringLiteral("prizes"), prizeList}, {QStringLiteral("price"), price},
              {QStringLiteral("numbers"), numbers}};
    pushChoice(c);
}

void GameEngine::runBondDraw(const QList<Money> &prizes, const QString &kind)
{
    // Rule t: the sum of the dice wins the top prize, the higher die the
    // second and the lower die the third. With equal dice the third prize
    // goes to the number below (two 1s: number 12).
    const QList<int> dice = rollDice();
    const int a = dice.value(0, 1);
    const int b = dice.value(1, a);
    const int high = qMax(a, b);
    int low = qMin(a, b);
    if (a == b)
        low = a == 1 ? 12 : a - 1;
    const QList<int> numbers{a + b, high, low};
    // Who holds the winning bonds, for the screens to show with the draw.
    // And whether they are in prison, where the bank pays no prize (rule i).
    QJsonArray prizeList;
    QJsonArray winners;
    QJsonArray jailed;
    for (int i = 0; i < numbers.size() && i < prizes.size(); ++i) {
        prizeList.append(prizes.at(i));
        PlayerId holderId = NoPlayer;
        bool holderJailed = false;
        for (const BondType &bt : m_securities.bonds) {
            if (bt.number != numbers.at(i))
                continue;
            for (const Player &holder : m_state.players) {
                if (!holder.bankrupt && holder.bonds.contains(bt.id)) {
                    holderId = holder.id;
                    holderJailed = inPrison(holder);
                }
            }
        }
        winners.append(holderId);
        jailed.append(holderJailed);
    }
    emitEvent(QStringLiteral("bondDraw"),
              {{QStringLiteral("kind"), kind}, {QStringLiteral("dice"), toJsonArray(dice)}, {QStringLiteral("numbers"), toJsonArray(numbers)},
               {QStringLiteral("prizes"), prizeList}, {QStringLiteral("winners"), winners}, {QStringLiteral("inPrison"), jailed}});
    for (int i = 0; i < numbers.size() && i < prizes.size(); ++i) {
        for (const BondType &bt : m_securities.bonds) {
            if (bt.number != numbers.at(i))
                continue;
            for (Player &holder : m_state.players) {
                if (holder.bankrupt || !holder.bonds.contains(bt.id))
                    continue;
                // A winning bond goes back to the bank; in prison (rule i)
                // the prize is not paid and the bond is kept.
                const bool jailed = inPrison(holder);
                QJsonObject won{{QStringLiteral("player"), holder.id},
                                {QStringLiteral("bond"), bt.id},
                                {QStringLiteral("number"), bt.number},
                                {QStringLiteral("prize"), prizes.at(i)}};
                if (jailed)
                    won.insert(QStringLiteral("inPrison"), true);
                emitEvent(QStringLiteral("bondWon"), won);
                if (!jailed && bankPays(holder, prizes.at(i), QStringLiteral("bondPrize")))
                    holder.bonds.removeOne(bt.id);
            }
        }
    }
}

void GameEngine::startAuction(Player &p)
{
    // Square 46: the bank sells one bond to the highest bidder. Bids are
    // sealed; the winner picks the bond by number among those the bank has.
    const QStringList bonds = bankBonds();
    if (bonds.isEmpty()) {
        m_state.auctionsLeft = 0;
        emitEvent(QStringLiteral("auctionNoBonds"), {{QStringLiteral("player"), p.id}});
        return;
    }
    Money face = 0;
    for (const QString &id : bonds)
        face = qMax(face, m_securities.bond(id)->face);
    m_state.auctionBonds = bonds;
    m_state.auctionMinimum = qMax<Money>(face, 1);
    m_state.auctionBidders.clear();
    m_bids.clear();
    const int n = static_cast<int>(m_state.players.size());
    for (int i = 0; i < n; ++i) {
        const Player &o = m_state.players[static_cast<std::size_t>(m_state.playerAt(m_state.currentIndex + i))];
        if (!o.bankrupt && (!m_state.cartel.has(o.id) || m_state.cartel.director == o.id))
            m_state.auctionBidders.append(o.id);
    }
    setPhase(Phase::AwaitBids);
    emitEvent(QStringLiteral("auctionStarted"),
              {{QStringLiteral("player"), p.id}, {QStringLiteral("bonds"), QJsonArray::fromStringList(bonds)},
               {QStringLiteral("minimum"), m_state.auctionMinimum}});
}

bool GameEngine::startCardAuction(Player &seller, const QString &card)
{
    QList<PlayerId> bidders;
    const int n = static_cast<int>(m_state.players.size());
    for (int i = 1; i < n; ++i) {
        const Player &o = m_state.players[static_cast<std::size_t>(m_state.playerAt(m_state.currentIndex + i))];
        if (!o.bankrupt && !samePurse(o.id, seller.id) && !cartelMemberOnly(o))
            bidders.append(o.id);
    }
    if (bidders.isEmpty())
        return false;
    m_state.auctionCard = card;
    m_state.auctionSeller = seller.id;
    m_state.auctionReturn = m_state.phase;
    m_state.auctionMinimum = 1;
    m_state.auctionBidders = bidders;
    m_bids.clear();
    setPhase(Phase::AwaitBids);
    emitEvent(QStringLiteral("cardAuctionStarted"),
              {{QStringLiteral("player"), seller.id}, {QStringLiteral("card"), card}});
    return true;
}

GameEngine::Result GameEngine::placeBid(const Command &cmd)
{
    if (m_state.phase != Phase::AwaitBids || !m_state.auctionBidders.contains(cmd.player))
        return Result::fail(QStringLiteral("You cannot bid now"));
    const Player *bidder = m_state.findPlayer(cmd.player);
    const Money amount = cmd.args.value(QStringLiteral("amount")).toInteger();
    if (amount != 0 && (amount < m_state.auctionMinimum || amount > bidder->cash))
        return Result::fail(QStringLiteral("Invalid bid"));
    m_bids.insert(cmd.player, amount);
    m_state.auctionBidders.removeOne(cmd.player);
    emitEvent(QStringLiteral("bidPlaced"), {{QStringLiteral("player"), cmd.player}, {QStringLiteral("pass"), amount == 0}});
    if (m_state.auctionBidders.isEmpty())
        finishAuction();
    afterCommand();
    refreshOffers();
    emit stateChanged();
    return {};
}

void GameEngine::finishAuction()
{
    // Highest bid wins; on a tie, the bidder nearest in turn order.
    const int n = static_cast<int>(m_state.players.size());
    Player *winner = nullptr;
    Money best = 0;
    for (int i = 0; i < n; ++i) {
        Player &o = m_state.players[static_cast<std::size_t>(m_state.playerAt(m_state.currentIndex + i))];
        const Money bid = m_bids.value(o.id, 0);
        if (bid > best) {
            best = bid;
            winner = &o;
        }
    }
    m_state.auctionBidders.clear();
    m_state.auctionMinimum = 0;
    m_bids.clear();
    if (!m_state.auctionCard.isEmpty()) {
        // A card sold by a player: the money goes to the seller.
        const QString card = m_state.auctionCard;
        Player *seller = m_state.findPlayer(m_state.auctionSeller);
        m_state.auctionCard.clear();
        m_state.auctionSeller = NoPlayer;
        setPhase(m_state.auctionReturn);
        if (!winner || !seller || !seller->cards.removeOne(card)) {
            emitEvent(QStringLiteral("cardUnsold"), {{QStringLiteral("player"), seller ? seller->id : NoPlayer}, {QStringLiteral("card"), card}});
            return;
        }
        purse(*winner).cash -= best;
        purse(*seller).cash += best;
        winner->cards.append(card);
        emitEvent(QStringLiteral("cardSold"),
                  {{QStringLiteral("player"), winner->id}, {QStringLiteral("seller"), seller->id},
                   {QStringLiteral("card"), card}, {QStringLiteral("amount"), best}});
        return;
    }
    const QStringList bonds = m_state.auctionBonds;
    m_state.auctionBonds.clear();
    setPhase(Phase::AwaitEndTurn);
    if (!winner) {
        emitEvent(QStringLiteral("auctionUnsold"), {{QStringLiteral("bonds"), QJsonArray::fromStringList(bonds)}});
        finishBondAuction(nullptr, {}, 0);
        return;
    }
    // The winner pays, then picks the bond by its number; with one bond
    // left there is nothing to pick.
    winner->cash -= best;
    if (bonds.size() == 1) {
        finishBondAuction(winner, bonds.constFirst(), best);
        return;
    }
    Choice c;
    c.kind = QStringLiteral("pickBond");
    c.player = winner->id;
    c.options = bonds;
    c.data = {{QStringLiteral("amount"), best}, {QStringLiteral("numbers"), bondNumbers(bonds)}};
    pushChoice(c);
}

void GameEngine::finishBondAuction(Player *winner, const QString &bond, Money amount)
{
    if (winner) {
        winner->bonds.append(bond);
        emitEvent(QStringLiteral("auctionWon"),
                  {{QStringLiteral("player"), winner->id}, {QStringLiteral("bond"), bond}, {QStringLiteral("amount"), amount}});
    }
    // Square 60 in "Goda tider": the next of the bonds that are left.
    if (m_state.auctionsLeft > 0 && winner) {
        --m_state.auctionsLeft;
        startAuction(current());
    } else {
        m_state.auctionsLeft = 0;
    }
}

Money GameEngine::saleValue(int square) const
{
    const Deed *d = deedAt(square);
    if (!d || !d->buyBack)
        return 0;
    const bool built = m_state.buildings.value(square, 0) > 0;
    return (built ? d->buyBack->built : d->buyBack->plain).value_or(0);
}

Money GameEngine::stockPrice(const StockType &st) const
{
    // "Baisse" and "Hausse" (rule d) change what the bank asks for shares.
    const QJsonObject head = headlineEffect();
    if (head.value(QStringLiteral("type")).toString() != QLatin1StringView("stockPrices"))
        return st.face;
    const QString face = QString::number(st.face);
    if (const QJsonObject sell = head.value(QStringLiteral("sell")).toObject(); sell.contains(face))
        return sell.value(face).toInteger();
    if (const int percent = head.value(QStringLiteral("sellPercent")).toInt(); percent > 0
        && !intList(head.value(QStringLiteral("sellExceptPercents"))).contains(st.percent))
        return st.face * percent / 100;
    return st.face;
}

Money GameEngine::stockBuyBack(const StockType &st) const
{
    if (!st.buyBack || *st.buyBack <= 0)
        return 0;
    const QJsonObject head = headlineEffect();
    const Money base = *st.buyBack;
    if (head.value(QStringLiteral("type")).toString() == QLatin1StringView("stockPrices")) {
        const QString face = QString::number(st.face);
        if (const QJsonObject buy = head.value(QStringLiteral("buyBack")).toObject(); buy.contains(face))
            return buy.value(face).toInteger();
        if (intList(head.value(QStringLiteral("buyBackExceptPercents"))).contains(st.percent))
            return base;
    }
    if (const int percent = head.value(QStringLiteral("buyBackPercent")).toInt(); percent > 0)
        return base * percent / 100;
    return base;
}

void GameEngine::declareBankrupt(Player &p)
{
    if (p.bankrupt)
        return;
    // A cartel that cannot pay: all its members leave the game.
    if (m_state.cartel.has(p.id)) {
        const QList<PlayerId> members = m_state.cartel.members;
        emitEvent(QStringLiteral("cartelBankrupt"), {{QStringLiteral("director"), m_state.cartel.director}});
        m_state.cartel.director = NoPlayer;
        m_state.cartel.members.clear();
        m_state.cartel.salary = 0;
        m_state.cartel.dissolvePending = false;
        for (PlayerId id : members) {
            if (Player *m = m_state.findPlayer(id))
                declareBankrupt(*m);
        }
        return;
    }
    // Rule u: the bank takes over whatever is left.
    p.bankrupt = true;
    p.cash = 0;
    p.deposit = 0;
    p.stocks.clear();
    p.bonds.clear();
    for (const QString &id : std::as_const(p.cards))
        m_borstips.release(id);
    p.cards.clear();
    p.vehicle.clear();
    p.ticketPrice = 0;
    p.bail = p.bill = p.billDue = 0;
    p.prisonPending = false;
    for (auto it = m_state.owners.begin(); it != m_state.owners.end();) {
        if (it.value() == p.id) {
            m_state.buildings.remove(it.key());
            m_state.mortgages.remove(it.key());
            it = m_state.owners.erase(it);
        } else {
            ++it;
        }
    }
    checkGroup();
    dropChoicesOf(p.id);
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
    // The object of the game: own every share except the free share. A
    // cartel's shares are sold when it is dissolved, so they do not count.
    if (m_state.cartel.has(p.id))
        return;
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
    m_state.choices.clear();
    emitEvent(QStringLiteral("gameOver"), {{QStringLiteral("winner"), winner}, {QStringLiteral("reason"), reason}});
}

// --- The cartel (optional addition) ---------------------------------------

Player &GameEngine::purse(Player &p)
{
    if (m_state.cartel.has(p.id) && m_state.cartel.director != p.id) {
        if (Player *d = m_state.findPlayer(m_state.cartel.director))
            return *d;
    }
    return p;
}

const Player &GameEngine::purse(const Player &p) const
{
    if (m_state.cartel.has(p.id) && m_state.cartel.director != p.id) {
        if (const Player *d = m_state.findPlayer(m_state.cartel.director))
            return *d;
    }
    return p;
}

bool GameEngine::samePurse(PlayerId a, PlayerId b) const
{
    if (a == NoPlayer || b == NoPlayer)
        return false;
    return a == b || (m_state.cartel.has(a) && m_state.cartel.has(b));
}

void GameEngine::noteCartelPlot(const Player &p, int square)
{
    if (m_state.cartel.has(p.id) && !m_state.cartel.plots.contains(square))
        m_state.cartel.plots.append(square);
}

void GameEngine::afterCommand()
{
    if (m_state.phase == Phase::GameOver || !m_state.choices.isEmpty() || !m_state.debts.isEmpty()
        || (m_state.phase != Phase::AwaitRoll && m_state.phase != Phase::AwaitEndTurn))
        return;
    if (m_state.cartel.dissolvePending)
        dissolveCartel();
    else
        offerCartel();
}

void GameEngine::offerCartel()
{
    // When a player owns the industrial plots 41–43 or the 100 000 kr share,
    // the others may join a cartel against that player; not those in prison.
    Cartel &k = m_state.cartel;
    if (!m_rules.cartel || k.used || k.inviting != NoPlayer)
        return;
    const Deed *g = groupDeed();
    for (const Player &t : m_state.players) {
        if (t.bankrupt || k.offered.contains(t.id))
            continue;
        bool leads = g && t.stocks.contains(g->requiresStock);
        if (!leads && g) {
            leads = std::all_of(g->squares.cbegin(), g->squares.cend(), [&](int s) { return m_state.ownerOf(s) == t.id; });
        }
        if (!leads)
            continue;
        QList<PlayerId> asked;
        for (const Player &o : m_state.players) {
            if (o.id != t.id && !o.bankrupt && !inPrison(o))
                asked.append(o.id);
        }
        k.offered.append(t.id);
        if (asked.size() < 2)
            continue;
        k.inviting = t.id;
        k.joined.clear();
        emitEvent(QStringLiteral("cartelProposed"), {{QStringLiteral("target"), t.id}});
        for (PlayerId id : asked) {
            Choice c;
            c.kind = QStringLiteral("joinCartel");
            c.player = id;
            c.options = {QStringLiteral("join"), QStringLiteral("stayOut")};
            c.data = {{QStringLiteral("target"), t.id}, {QStringLiteral("salary"), m_rules.cartelSalary}};
            pushChoice(c);
        }
        return;
    }
}

void GameEngine::answerCartel(PlayerId id, bool join)
{
    Cartel &k = m_state.cartel;
    if (join)
        k.joined.append(id);
    for (const Choice &c : std::as_const(m_state.choices)) {
        if (c.kind == QLatin1StringView("joinCartel"))
            return; // still waiting for others
    }
    const PlayerId target = k.inviting;
    k.inviting = NoPlayer;
    if (k.joined.size() < 2) {
        emitEvent(QStringLiteral("cartelNotFormed"), {{QStringLiteral("target"), target}});
        k.joined.clear();
        return;
    }
    // The director is chosen by lot; the others pay towards the salary and
    // hand over all their cash, shares and bonds. Everyone to square 1.
    k.members = k.joined;
    k.joined.clear();
    k.target = target;
    k.director = k.members.at(static_cast<int>(m_rng.bounded(static_cast<quint32>(k.members.size()))));
    k.used = true;
    k.salary = 0;
    k.plots.clear();
    k.buildings.clear();
    Player *d = m_state.findPlayer(k.director);
    QJsonArray members;
    for (PlayerId id : std::as_const(k.members)) {
        Player *m = m_state.findPlayer(id);
        members.append(id);
        if (m == d)
            continue;
        const Money salary = qMin(qMax<Money>(0, m->cash), m_rules.cartelSalary);
        m->cash -= salary;
        k.salary += salary;
        d->cash += m->cash;
        m->cash = 0;
        d->stocks.append(m->stocks);
        d->bonds.append(m->bonds);
        m->stocks.clear();
        m->bonds.clear();
    }
    k.startLaps = d->laps;
    emitEvent(QStringLiteral("cartelFormed"),
              {{QStringLiteral("director"), k.director},
               {QStringLiteral("target"), target},
               {QStringLiteral("members"), members},
               {QStringLiteral("salary"), k.salary}});
    for (PlayerId id : std::as_const(k.members)) {
        Player *m = m_state.findPlayer(id);
        if (m->position != 1)
            movePlayer(*m, {1}, QStringLiteral("jump"), false);
    }
}

Money GameEngine::bankValue(const Deed &d, bool built) const
{
    // What the bank gives for a plot it takes back from a cartel: the
    // buy-back value, or for plots it does not buy back, the loan value.
    if (d.buyBack) {
        if (const auto v = built ? d.buyBack->built : d.buyBack->plain)
            return *v;
    }
    if (d.loan) {
        if (const auto v = built && d.loan->built ? d.loan->built : d.loan->plain)
            return *v;
    }
    return 0;
}

void GameEngine::dissolveCartel()
{
    Cartel &k = m_state.cartel;
    k.dissolvePending = false;
    Player *d = m_state.findPlayer(k.director);
    if (!d)
        return;
    // Securities, and plots and buildings bought while it existed, are sold
    // to the bank; then the cash is shared equally among the members.
    Money sold = 0;
    for (const QString &id : std::as_const(d->stocks)) {
        if (const StockType *st = m_securities.stock(id))
            sold += stockBuyBack(*st);
    }
    for (const QString &id : std::as_const(d->bonds)) {
        if (const BondType *bt = m_securities.bond(id))
            sold += bt->face;
    }
    d->stocks.clear();
    d->bonds.clear();
    for (int square : std::as_const(k.plots)) {
        if (!samePurse(m_state.ownerOf(square), d->id))
            continue;
        const Deed *deed = deedAt(square);
        const bool built = m_state.buildings.value(square, 0) > 0;
        sold += qMax<Money>(0, (deed ? bankValue(*deed, built) : 0) - m_state.mortgages.value(square, 0));
        if (Player *owner = m_state.findPlayer(m_state.ownerOf(square)))
            collectPool(*owner, square);
        m_state.owners.remove(square);
        m_state.buildings.remove(square);
        m_state.mortgages.remove(square);
    }
    for (int square : std::as_const(k.buildings)) {
        if (!m_state.buildings.contains(square) || !samePurse(m_state.ownerOf(square), d->id))
            continue;
        if (const Deed *deed = deedAt(square))
            sold += qMax<Money>(0, bankValue(*deed, true) - bankValue(*deed, false));
        m_state.buildings.remove(square);
    }
    checkGroup();
    const Money total = d->cash + sold;
    const Money share = total / qMax<qsizetype>(1, k.members.size());
    QJsonArray members;
    for (PlayerId id : std::as_const(k.members)) {
        Player *m = m_state.findPlayer(id);
        members.append(id);
        if (m && !m->bankrupt)
            m->cash = share;
    }
    // The director's salary.
    d->cash += k.salary;
    emitEvent(QStringLiteral("cartelDissolved"),
              {{QStringLiteral("director"), d->id},
               {QStringLiteral("members"), members},
               {QStringLiteral("sold"), sold},
               {QStringLiteral("share"), share},
               {QStringLiteral("salary"), k.salary}});
    const QList<PlayerId> was = k.members;
    k.director = NoPlayer;
    k.members.clear();
    k.salary = 0;
    k.plots.clear();
    k.buildings.clear();
    for (PlayerId id : was) {
        Player *m = m_state.findPlayer(id);
        if (m && !m->bankrupt && m->position != 1)
            movePlayer(*m, {1}, QStringLiteral("jump"), false);
    }
}

// --- Koncernen (rule v) ----------------------------------------------------

const Deed *GameEngine::groupDeed() const
{
    return m_deeds.ofKind(QStringLiteral("group"));
}

const Deed *GameEngine::deedAt(int square) const
{
    if (m_state.groupOwner != NoPlayer) {
        if (const Deed *g = groupDeed(); g && g->squares.contains(square))
            return g;
    }
    return m_deeds.forSquare(square);
}

void GameEngine::buyGroup(Player &p, Money price)
{
    // Every owner of 41–43, the buyer too, must sell them to the bank.
    const Deed *g = groupDeed();
    if (!g)
        return;
    for (int square : g->squares) {
        const PlayerId owner = m_state.ownerOf(square);
        if (Player *o = owner == NoPlayer ? nullptr : m_state.findPlayer(owner))
            sellToBank(*o, square, {}, qMax<Money>(0, saleValue(square) - m_state.mortgages.value(square, 0)), true);
    }
    p.cash -= price;
    m_state.groupOwner = p.id;
    for (int square : g->squares) {
        m_state.owners.insert(square, p.id);
        m_state.boughtThisTurn.append(square);
        noteCartelPlot(p, square);
    }
    emitEvent(QStringLiteral("groupBought"), {{QStringLiteral("player"), p.id}, {QStringLiteral("price"), price}});
}

void GameEngine::checkGroup()
{
    if (m_state.groupOwner == NoPlayer)
        return;
    const Deed *g = groupDeed();
    for (int square : g ? g->squares : QList<int>()) {
        if (m_state.ownerOf(square) == m_state.groupOwner)
            return;
    }
    emitEvent(QStringLiteral("groupDissolved"), {{QStringLiteral("player"), m_state.groupOwner}});
    m_state.groupOwner = NoPlayer;
}

void GameEngine::usePermit(Player &p, const QString &permit)
{
    // Rule h: a site permit is used once, on one turn: "tomter" and "aktier",
    // so it buys any number that turn, and goes back to the bank when the
    // turn ends (returnPermits).
    if (permit.isEmpty() || !p.permits.contains(permit) || p.permitsInUse.contains(permit))
        return;
    p.permitsInUse.append(permit);
}

void GameEngine::noteBankPurchase(const Player &p, BankPurchase b, bool permitWasInUse)
{
    if (m_state.phase == Phase::GameOver)
        return;
    b.startedPermit = !b.permit.isEmpty() && !permitWasInUse && p.permitsInUse.contains(b.permit);
    m_state.undoable.append(b);
}

bool GameEngine::undoStillPossible(const Player &p, const BankPurchase &b) const
{
    // Not once it was sold, mortgaged or built on, or the share or bond has
    // gone; the plot must be as bought.
    if (b.kind == QLatin1StringView("plot"))
        return m_state.ownerOf(b.square) == p.id && !m_state.buildings.contains(b.square)
            && !m_state.mortgages.contains(b.square);
    if (b.kind == QLatin1StringView("stock"))
        return p.stocks.contains(b.id);
    if (b.kind == QLatin1StringView("bond"))
        return p.bonds.contains(b.id);
    return false;
}

GameEngine::Result GameEngine::undoPurchase(Player &p, const Command &cmd)
{
    const int square = cmd.args.value(QStringLiteral("square")).toInt(0);
    const QString stock = cmd.args.value(QStringLiteral("stock")).toString();
    const QString bond = cmd.args.value(QStringLiteral("bond")).toString();
    qsizetype at = -1;
    for (qsizetype i = 0; i < m_state.undoable.size() && at < 0; ++i) {
        const BankPurchase &b = m_state.undoable.at(i);
        if ((square && b.kind == QLatin1StringView("plot") && b.square == square)
            || (!stock.isEmpty() && b.kind == QLatin1StringView("stock") && b.id == stock)
            || (!bond.isEmpty() && b.kind == QLatin1StringView("bond") && b.id == bond))
            at = i;
    }
    if (at < 0 || !undoStillPossible(p, m_state.undoable.at(at)))
        return Result::fail(QStringLiteral("You cannot undo that now"));
    const BankPurchase b = m_state.undoable.takeAt(at);
    p.cash += b.price;
    QJsonObject ev{{QStringLiteral("player"), p.id}, {QStringLiteral("kind"), b.kind}, {QStringLiteral("price"), b.price}};
    if (b.kind == QLatin1StringView("plot")) {
        m_state.owners.remove(b.square);
        m_state.boughtThisTurn.removeOne(b.square);
        if (b.cartelPlot)
            m_state.cartel.plots.removeOne(b.square);
        ev.insert(QStringLiteral("square"), b.square);
    } else if (b.kind == QLatin1StringView("stock")) {
        p.stocks.removeOne(b.id);
        ev.insert(QStringLiteral("stock"), b.id);
    } else {
        p.bonds.removeOne(b.id);
        m_state.bondPurchase = true; // the one bond may be bought again (rule a)
        ev.insert(QStringLiteral("bond"), b.id);
    }
    // Rule h: the site permit is not used after all when nothing else bought
    // or built with it this turn; else a later purchase now started its use.
    if (b.startedPermit) {
        auto next = std::find_if(m_state.undoable.begin(), m_state.undoable.end(),
                                 [&b](const BankPurchase &o) { return o.permit == b.permit; });
        if (next != m_state.undoable.end())
            next->startedPermit = true;
        else if (m_state.builtThisTurn.isEmpty())
            p.permitsInUse.removeOne(b.permit);
    }
    emitEvent(QStringLiteral("purchaseUndone"), ev);
    return {};
}

void GameEngine::returnPermits(Player &p)
{
    for (const QString &permit : std::as_const(p.permitsInUse)) {
        if (p.permits.removeOne(permit))
            emitEvent(QStringLiteral("permitUsed"), {{QStringLiteral("player"), p.id}, {QStringLiteral("permit"), permit}});
    }
    p.permitsInUse.clear();
}

const Deed *GameEngine::vehicleDeed(const Player &p) const
{
    return p.vehicle.isEmpty() ? nullptr : m_deeds.byId(p.vehicle);
}

// --- Offers ----------------------------------------------------------------

Money GameEngine::rentFor(const Player &payer, int square, int *discountPercent) const
{
    if (discountPercent)
        *discountPercent = 0;
    const Deed *d = deedAt(square);
    if (!d || !d->rent)
        return 0;
    const bool built = m_state.buildings.value(square, 0) > 0;
    const Money base = (built ? d->rent->built : d->rent->plain).value_or(0);
    if (!built)
        return base;
    // Rule s: 10 % off per share the payer owns in a built-on property.
    int shares = 0;
    for (const QString &id : purse(payer).stocks) {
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
        const Deed *d = deedAt(it.key());
        used += it.value() > 0 && d && d->building == type ? 1 : 0;
    }
    return m_rules.buildingSupply.value(type, 0) - used;
}

bool GameEngine::canDoBusiness(const Player &p) const
{
    return !p.bankrupt && p.id == m_state.currentPlayerId() && !cartelMemberOnly(p)
        && (m_state.phase == Phase::AwaitRoll || m_state.phase == Phase::AwaitEndTurn);
}

bool GameEngine::cartelMemberOnly(const Player &p) const
{
    // The director alone does the cartel's business.
    return m_state.cartel.has(p.id) && m_state.cartel.director != p.id;
}

// Site permits A and B "may be sold to another player" (rule h): a player
// bids for one, and its owner decides whether to sell.
GameEngine::Result GameEngine::bidForPermit(const Command &cmd)
{
    if (m_state.phase != Phase::AwaitRoll && m_state.phase != Phase::AwaitEndTurn)
        return Result::fail(QStringLiteral("You cannot bid now"));
    const Player *buyer = m_state.findPlayer(cmd.player);
    const QString permit = cmd.args.value(QStringLiteral("permit")).toString();
    const PlayerId sellerId = cmd.args.value(QStringLiteral("seller")).toInt(NoPlayer);
    const Money price = cmd.args.value(QStringLiteral("price")).toInteger();
    const Player *seller = m_state.findPlayer(sellerId);
    if (!buyer || buyer->bankrupt || cartelMemberOnly(*buyer))
        return Result::fail(QStringLiteral("You cannot bid now"));
    if (!seller || seller->bankrupt || !seller->permits.contains(permit) || seller->permitsInUse.contains(permit)
        || samePurse(sellerId, buyer->id))
        return Result::fail(QStringLiteral("That permit is not for sale"));
    if (price <= 0 || price > purse(*buyer).cash)
        return Result::fail(QStringLiteral("Invalid bid"));
    Choice c;
    c.kind = QStringLiteral("sellPermit");
    c.player = sellerId;
    c.options = {QStringLiteral("sell"), QStringLiteral("refuse")};
    c.data = {{QStringLiteral("buyer"), buyer->id}, {QStringLiteral("permit"), permit}, {QStringLiteral("price"), price}};
    pushChoice(c);
    afterCommand();
    refreshOffers();
    emit stateChanged();
    return {};
}

// Rule b: a sale to the bank or a loan at any time, by any player.
GameEngine::Result GameEngine::bankDeal(const Command &cmd)
{
    Player *found = m_state.findPlayer(cmd.player);
    if (!found)
        return Result::fail(QStringLiteral("No such player"));
    Player &p = *found;
    const int square = cmd.args.value(QStringLiteral("square")).toInt();
    if (cmd.type == CommandType::Mortgage) {
        const QList<Offer> offers = computeLoans(p);
        const Offer *o = findOffer(offers, {"mortgage"}, square);
        if (!o)
            return Result::fail(QStringLiteral("You cannot mortgage that"));
        const Money amount = o->price;
        m_state.mortgages[square] += amount;
        purse(p).cash += amount;
        emitEvent(QStringLiteral("mortgaged"),
                  {{QStringLiteral("player"), p.id}, {QStringLiteral("square"), square}, {QStringLiteral("amount"), amount}});
    } else {
        const QString stock = cmd.args.value(QStringLiteral("stock")).toString();
        const QList<Offer> offers = computeSales(p);
        const Offer *o = findOffer(offers, {"sellPlot", "sellStock"}, square, stock);
        if (!o)
            return Result::fail(QStringLiteral("The bank does not buy that"));
        sellToBank(p, square, stock, o->price);
    }
    afterCommand();
    refreshOffers();
    emit stateChanged();
    return {};
}

bool GameEngine::canDealWithBank(const Player &p) const
{
    // Rule b: loans and buy-backs during the game, in or out of turn; in a
    // cartel only by the director.
    return !p.bankrupt && !cartelMemberOnly(p) && m_state.phase != Phase::Lobby && m_state.phase != Phase::GameOver;
}

bool GameEngine::inTurn(const Player &p) const
{
    return !p.bankrupt && p.id == m_state.currentPlayerId() && !cartelMemberOnly(p) && m_state.phase != Phase::Lobby
        && m_state.phase != Phase::GameOver && m_state.phase != Phase::AwaitBids && m_state.phase != Phase::AwaitChoice;
}

QList<Offer> GameEngine::computePurchases(const Player &p) const
{
    QList<Offer> offers;
    if (!canDoBusiness(p))
        return offers;
    const QJsonObject head = headlineEffect();
    // "Köpstopp" (rule d), except for holders of the site permits it names,
    // each for what it buys (decided by the owner of the game): A plots and
    // places, B shares. Buying past it, even on a bank square, uses that
    // permit (rule h).
    const bool buyStop = head.value(QStringLiteral("type")).toString() == QLatin1StringView("buyStop");
    const auto passes = [&](const QString &permit) {
        return !buyStop || (p.permits.contains(permit) && head.value(QStringLiteral("exemptPermits")).toArray().contains(permit));
    };
    // Rule a: on the bank squares, and only before throwing; rule h: anywhere
    // with a site permit (A: plots and places, B: shares), any number of them
    // on the turn it is used, but also only before throwing: the permit lifts the place,
    // not the time. A permit received on landing is first used next turn.
    // Rule i: on square 45 the player does business before going to prison.
    const bool beforeThrow = m_state.phase == Phase::AwaitRoll || p.prisonPending;
    const bool bank = m_rules.isBuySquare(p.position) && beforeThrow;
    const bool plots = passes(QStringLiteral("A")) && (bank || (beforeThrow && p.permits.contains(QStringLiteral("A"))));
    const bool shares = passes(QStringLiteral("B")) && (bank || (beforeThrow && p.permits.contains(QStringLiteral("B"))));
    if (plots) {
        // Any unowned plot, traffic or amusement place. The Sports cabin, the
        // inherited plot and the site permits are not sold; 41–43 not while
        // Koncernen owns them.
        static const QStringList kinds{QStringLiteral("residential"), QStringLiteral("commercial"),
                                       QStringLiteral("industrial"), QStringLiteral("transport"),
                                       QStringLiteral("amusement")};
        const Deed *g = groupDeed();
        for (const Deed &d : m_deeds.deeds) {
            if (d.squares.size() != 1 || !kinds.contains(d.kind) || !d.price || m_state.owners.contains(d.square()))
                continue;
            if (g && m_state.groupOwner != NoPlayer && g->squares.contains(d.square()))
                continue;
            Offer o;
            o.kind = QStringLiteral("plot");
            o.square = d.square();
            o.price = *d.price;
            o.permit = bank && !buyStop ? QString() : QStringLiteral("A");
            offers.append(o);
        }
        // Rule v: Koncernen, for a player with its share and an industrial plot.
        if (g && g->price && m_state.groupOwner == NoPlayer && p.stocks.contains(g->requiresStock)
            && std::any_of(g->squares.cbegin(), g->squares.cend(), [&](int s) { return m_state.ownerOf(s) == p.id; })) {
            Offer o;
            o.kind = QStringLiteral("group");
            o.square = g->square();
            o.price = *g->price;
            o.permit = bank && !buyStop ? QString() : QStringLiteral("A");
            offers.append(o);
        }
    }
    if (shares) {
        for (const StockType &st : m_securities.stocks) {
            if (st.free || securityHeld(st.id))
                continue;
            Offer o;
            o.kind = QStringLiteral("stock");
            o.stock = st.id;
            o.price = stockPrice(st);
            o.permit = bank && !buyStop ? QString() : QStringLiteral("B");
            offers.append(o);
        }
    }
    if (m_state.bondPurchase) {
        // Rule a: one bond on squares 59 and 60 and with the great draw.
        for (const BondType &bt : m_securities.bonds) {
            if (bt.free || securityHeld(bt.id))
                continue;
            Offer o;
            o.kind = QStringLiteral("bond");
            o.stock = bt.id;
            o.price = bt.face;
            offers.append(o);
        }
    }
    return offers;
}

QList<Offer> GameEngine::computeLoans(const Player &p) const
{
    // Rules b and c: mortgage at any time (not what was bought or built this
    // turn, see loanValue); redeem when it is your turn to throw, or on
    // square 45 before going to prison (rule i: all business first).
    QList<Offer> offers;
    if (!canDealWithBank(p))
        return offers;
    const bool redeem = p.id == m_state.currentPlayerId() && (m_state.phase == Phase::AwaitRoll || p.prisonPending);
    for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
        if (!samePurse(it.value(), p.id))
            continue;
        Offer o;
        o.square = it.key();
        if (m_state.mortgages.contains(it.key())) {
            // A house built on a mortgaged plot can be mortgaged too.
            const Money more = loanValue(it.key()) - m_state.mortgages.value(it.key());
            if (more > 0) {
                Offer m = o;
                m.kind = QStringLiteral("mortgage");
                m.price = more;
                offers.append(m);
            }
            if (!redeem)
                continue;
            o.kind = QStringLiteral("redeem");
            o.price = m_state.mortgages.value(it.key());
        } else {
            o.kind = QStringLiteral("mortgage");
            o.price = loanValue(it.key());
            if (o.price <= 0)
                continue;
        }
        offers.append(o);
    }
    return offers;
}

QList<Offer> GameEngine::computeSales(const Player &p) const
{
    // Rule b: the bank buys back plots (see the deeds), traffic and amusement
    // places and shares, at any time during the game.
    QList<Offer> offers;
    if (!canDealWithBank(p))
        return offers;
    for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it) {
        if (it.value() != p.id)
            continue;
        const Money net = saleValue(it.key()) - m_state.mortgages.value(it.key(), 0);
        if (net <= 0)
            continue;
        Offer o;
        o.kind = QStringLiteral("sellPlot");
        o.square = it.key();
        o.price = net;
        offers.append(o);
    }
    for (const QString &id : p.stocks) {
        const StockType *st = m_securities.stock(id);
        const Money price = st ? stockBuyBack(*st) : 0;
        if (price <= 0)
            continue;
        Offer o;
        o.kind = QStringLiteral("sellStock");
        o.stock = id;
        o.price = price;
        offers.append(o);
    }
    return offers;
}

bool GameEngine::canDeposit(const Player &p) const
{
    // Rule m: in the bank (or the branch) after the first lap, not again until a lap later.
    return canDoBusiness(p) && !m_state.cartel.has(p.id) && m_rules.isBuySquare(p.position) && p.laps >= 1 && p.cash > 0
        && (p.depositLap < 0 || p.laps > p.depositLap);
}

bool GameEngine::canWithdraw(const Player &p) const
{
    // Rule b: a full lap between a deposit and a withdrawal.
    return canDoBusiness(p) && !m_state.cartel.has(p.id) && m_rules.isBuySquare(p.position) && p.deposit > 0
        && (p.depositLap < 0 || p.laps > p.depositLap);
}

QList<Offer> GameEngine::computeBuilds(const Player &p) const
{
    QList<Offer> offers;
    if (!inTurn(p))
        return offers;
    // "Byggstopp" (rule d), except for the holder of site permit A, who
    // then uses it for every building, also on plots passed (rule h).
    const QJsonObject head = headlineEffect();
    const bool buildStop = head.value(QStringLiteral("type")).toString() == QLatin1StringView("buildStop");
    if (buildStop && !exempt(p, head))
        return offers;
    static const QStringList kinds{QStringLiteral("residential"), QStringLiteral("commercial"),
                                   QStringLiteral("industrial"), QStringLiteral("group"),
                                   QStringLiteral("inheritedLot")};
    QList<int> seen;
    auto offer = [&](int square, const QString &permit) {
        if (seen.contains(square))
            return;
        const Deed *d = deedAt(square);
        if (!d || !kinds.contains(d->kind) || d->building.isEmpty() || !samePurse(m_state.ownerOf(square), p.id)
            || m_state.buildings.value(square, 0) > 0 || buildingsLeft(d->building) <= 0)
            return;
        seen.append(square);
        Offer o;
        o.kind = QStringLiteral("build");
        o.square = square;
        o.building = d->building;
        o.price = d->buildCost;
        o.permit = buildStop ? QStringLiteral("A") : permit;
        offers.append(o);
    };
    // Rule a: on your own plot when you pass or stop on it, one building each.
    // Rule j: the inherited plot only when about to throw.
    const int lot = m_board.firstOfType(SquareType::InheritedLot);
    for (int square : m_state.turnSquares) {
        if (square != lot)
            offer(square, {});
    }
    if (lot > 0 && m_state.phase == Phase::AwaitRoll)
        offer(lot, {});
    // Rule h: site permit A, anywhere.
    if (p.permits.contains(QStringLiteral("A"))) {
        for (auto it = m_state.owners.cbegin(); it != m_state.owners.cend(); ++it)
            offer(it.key(), QStringLiteral("A"));
    }
    return offers;
}

void GameEngine::refreshOffers()
{
    const Player *p = m_state.currentPlayer();
    // House rule: an undo only while the turn is the buyer's alone, and
    // while nothing has been done with what was bought.
    if (!p || (m_state.phase != Phase::AwaitRoll && m_state.phase != Phase::AwaitEndTurn))
        m_state.undoable.clear();
    m_state.undoable.removeIf([this, p](const BankPurchase &b) { return !undoStillPossible(*p, b); });
    m_state.purchases = p ? computePurchases(*p) : QList<Offer>();
    m_state.builds = p ? computeBuilds(*p) : QList<Offer>();
    // A building that costs more than the cash: what would pay for it.
    m_state.buildPlans.clear();
    for (const Offer &o : std::as_const(m_state.builds)) {
        if (p && p->cash < o.price)
            m_state.buildPlans.insert(o.square, raisePlan(*p, o.price, o.square));
    }
    m_state.loans = p ? computeLoans(*p) : QList<Offer>();
    m_state.sales = p ? computeSales(*p) : QList<Offer>();
    m_state.bankDeals.clear();
    for (const Player &o : m_state.players) {
        if (p && o.id == p->id)
            continue;
        QList<Offer> deals = computeLoans(o) + computeSales(o);
        if (!deals.isEmpty())
            m_state.bankDeals.insert(o.id, deals);
    }
    m_state.canDeposit = p && canDeposit(*p);
    m_state.canWithdraw = p && canWithdraw(*p);
    for (Debt &d : m_state.debts) {
        const Player *debtor = m_state.findPlayer(d.player);
        d.plan = debtor ? raisePlan(*debtor, 0) : QList<Offer>();
    }
    // A choice that costs more than the chooser has: what would cover it.
    for (Choice &c : m_state.choices) {
        c.plan.clear();
        const Player *member = m_state.findPlayer(c.player);
        if (!member || member->bankrupt || cartelMemberOnly(*member))
            continue;
        Money cost = 0;
        for (const QString &option : std::as_const(c.options))
            cost = qMax(cost, c.cost(option));
        if (purse(*member).cash < cost)
            c.plan = raisePlan(purse(*member), cost);
    }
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
