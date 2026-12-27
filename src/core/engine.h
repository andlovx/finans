// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/board.h"
#include "core/cards.h"
#include "core/command.h"
#include "core/deeds.h"
#include "core/rules.h"
#include "core/securities.h"
#include "core/state.h"

#include <QHash>
#include <QObject>
#include <QRandomGenerator>
#include <QSet>

#include <functional>
#include <memory>

namespace finans {

// The authoritative game rules. Only the server owns an engine; clients receive
// events and state snapshots. Every change of state is reported through
// eventOccurred() (fine grained, used for animation and logging) followed by a
// single stateChanged() per applied command.
class GameEngine : public QObject
{
    Q_OBJECT

public:
    struct Result {
        bool ok = true;
        QString error;
        static Result fail(QString e) { return {false, std::move(e)}; }
    };
    using DiceProvider = std::function<QList<int>(int count)>;

    GameEngine(Board board, Deeds deeds, Deck finanstidningen, Deck borstips, Securities securities,
               Rules rules, quint32 seed, QObject *parent = nullptr);

    // Engine with the bundled board, deeds, cards and securities.
    static std::unique_ptr<GameEngine> createDefault(const Rules &rules, quint32 seed,
                                                     QString *error = nullptr);

    void setDiceProvider(DiceProvider provider) { m_diceProvider = std::move(provider); }
    // Dice and shuffles from a seed of up to 256 bits (32 bytes) in place of
    // the 32 of the constructor's: too many to find by trying them all from
    // the throws seen. See server/fairplay.h.
    void reseed(const QByteArray &seed);

    // A saved game: the rules, the state, the order of both decks and the
    // sealed bids. restore() makes the engine of a saved game, with dice
    // of its own from `seed`; nullptr (and `error`) if it cannot.
    static constexpr int SaveVersion = 1;
    QJsonObject saveJson() const;
    static std::unique_ptr<GameEngine> restore(const QJsonObject &save, quint32 seed, QString *error = nullptr);

    PlayerId addPlayer(const QString &name, const QString &marker, bool ai);
    Result start();
    Result apply(const Command &cmd);
    // A player who settles their own debts (a person, not the computer):
    // when they cannot pay, the game waits while they take loans or sell
    // to the bank, or take the engine's suggestion (CommandType::SettleDebt).
    // Others pay at once, the engine taking loans and selling for them.
    // Turned off for a player in debt, the debt is settled as suggested.
    void setSettlesOwnDebts(PlayerId id, bool on);

    // For computer players that look ahead.
    // A copy of the game to try commands on, with dice of its own from
    // `seed`. Made for `viewer`, it knows no more than that player: both
    // decks are shuffled again and the other players' sealed bids dropped.
    // Without a viewer it is an exact copy (but for the dice). The copy
    // sends no signals anyone listens to.
    std::unique_ptr<GameEngine> clone(quint32 seed, PlayerId viewer = NoPlayer) const;
    // Every command `who` may send now; empty when the game waits for
    // someone else. Business (buying, building, the bank) comes first,
    // then rolling or ending the turn. Bids, deposits and withdrawals are
    // given in a few representative amounts.
    QList<Command> legalCommands(PlayerId who) const;
    const Deck &deck(DeckType type) const { return type == DeckType::Finanstidningen ? m_finanstidningen : m_borstips; }

    const GameState &state() const { return m_state; }
    const Board &board() const { return m_board; }
    const Rules &rules() const { return m_rules; }
    const Securities &securities() const { return m_securities; }
    const Deeds &deeds() const { return m_deeds; }
    // For tests that need a particular position; call refreshOffers() after changing it.
    GameState &stateForTesting() { return m_state; }
    void putCardOnTopForTesting(DeckType deck, const QString &id)
    {
        (deck == DeckType::Finanstidningen ? m_finanstidningen : m_borstips).moveToTop(id);
    }
    void refreshOffers();

    // Dividend a player would receive for their shares. stockPercentFilter
    // restricts to shares with that printed percentage (0 = all shares);
    // overridePercent replaces the printed percentage (0 = use printed).
    Money stockDividend(const Player &p, int stockPercentFilter = 0, int overridePercent = 0) const;
    // True while a player still in the game holds this share or bond.
    bool securityHeld(const QString &id) const;
    // Rent `payer` owes for landing on `square` (rule s discount included).
    Money rentFor(const Player &payer, int square, int *discountPercent = nullptr) const;
    // Buildings of this type (house, shop, factory) still in the bank.
    int buildingsLeft(const QString &type) const;
    // What the bank lends on a plot (rules c and n); 0 if it cannot be mortgaged.
    Money mortgageValue(int square) const;
    // What the bank lends on it now, in all: mortgageValue, but nothing on a
    // plot bought this turn and nothing on a house built this turn (house rule).
    Money loanValue(int square) const;
    // What the bank pays for a plot it buys back (rule b), before any loan is repaid.
    Money saleValue(int square) const;
    // The deed that applies to a square: Koncernen's for 41–43 while it is owned.
    const Deed *deedAt(int square) const;
    // The effect of the Finanstidningen headline lying face up, or empty.
    QJsonObject headlineEffect() const;
    // What the bank asks for a share and pays for it now (rule d headlines).
    Money stockPrice(const StockType &st) const;
    Money stockBuyBack(const StockType &st) const;
    // Rule i: serving time on the prison square.
    bool inPrison(const Player &p) const;

signals:
    void eventOccurred(const QJsonObject &event);
    // Every command passed to apply(), emitted before any events it causes.
    void commandReceived(const QJsonObject &command);
    // Emitted after commandReceived when apply() refuses the command.
    void commandRejected(const QJsonObject &command, const QString &error);
    void stateChanged();

private:
    Result applyCommand(const Command &cmd);
    Player &current();
    void emitEvent(const QString &type, QJsonObject data = {});
    void setPhase(Phase phase);
    void beginTurn(bool advance);
    void movePlayer(Player &p, const QList<int> &path, const QString &reason, bool gratuity = true);
    void moveTo(Player &p, int target, MoveDirection dir, const QString &reason, int depth);
    void walk(Player &p, int steps, int depth, bool back, const QString &reason);
    int diceSteps(const QList<int> &dice) const;
    void resolveLanding(Player &p, int depth);
    void landOnProperty(Player &p, const Square &sq, int depth);
    void landOnTraffic(Player &p, const Deed &d, PlayerId owner, int depth);
    // `forced`: the owner chose to sell, and the player on the square must
    // buy (rule f); the payment says so.
    void giveTicket(Player &p, const QJsonObject &data, bool forced = false);
    void landOnAmusement(Player &p, const Deed &d, PlayerId owner);
    void collectPool(Player &p, int square);
    void landOnInheritedLot(Player &p, const Square &sq);
    void chargeRent(Player &p, int square, PlayerId owner);
    void bankDay(Player &p);
    QStringList bankBonds() const; // the bonds the bank has, by number (not the free bond)
    QJsonObject bondNumbers(const QStringList &ids) const; // id -> number, for a choice's data
    void finishBondAuction(Player *winner, const QString &bond, Money amount);
    void sendToPrison(Player &p, int depth);
    bool hasImmunity(const Player &p) const;
    bool useImmunity(Player &p);
    void drawCard(Player &p, DeckType deck, int depth);
    void applyCardEffect(Player &p, const Card &card, int depth);
    // Forward or back; with `mayStay` the player may also stay.
    void pushMoveDirection(Player &p, int steps, bool noFinanstidningen, bool mayStay, int depth);
    QMap<QString, int> buildingsOf(const Player &p) const;
    Money buildingCharge(const Player &p, const QJsonObject &effect) const;
    bool exempt(const Player &p, const QJsonObject &effect) const;
    void pushChoice(const Choice &c);
    Result choose(const Command &cmd);
    void resolveChoice(const Choice &c, const QString &option);
    void dropChoicesOf(PlayerId id);
    const Deed *groupDeed() const;
    void buyGroup(Player &p, Money price);
    void checkGroup();
    void usePermit(Player &p, const QString &permit);
    // House rule: this turn's bank purchases may be undone (UndoPurchase).
    void noteBankPurchase(const Player &p, BankPurchase b, bool permitWasInUse);
    bool undoStillPossible(const Player &p, const BankPurchase &b) const;
    Result undoPurchase(Player &p, const Command &cmd);
    void returnPermits(Player &p);
    const Deed *vehicleDeed(const Player &p) const;
    bool canDoBusiness(const Player &p) const;
    bool inTurn(const Player &p) const;
    bool canDealWithBank(const Player &p) const;
    Result bankDeal(const Command &cmd);
    Result bidForPermit(const Command &cmd);
    // The cartel (optional addition).
    Player &purse(Player &p); // whose money a player uses: a member's is the director's
    const Player &purse(const Player &p) const;
    bool samePurse(PlayerId a, PlayerId b) const;
    bool cartelMemberOnly(const Player &p) const; // a member, not the director
    void noteCartelPlot(const Player &p, int square);
    void afterCommand();
    void offerCartel();
    void answerCartel(PlayerId id, bool join);
    void dissolveCartel();
    Money bankValue(const Deed &d, bool built) const;
    QList<Offer> computePurchases(const Player &p) const;
    QList<Offer> computeBuilds(const Player &p) const;
    QList<Offer> computeLoans(const Player &p) const;
    QList<Offer> computeSales(const Player &p) const;
    bool canDeposit(const Player &p) const;
    bool canWithdraw(const Player &p) const;
    Result placeBid(const Command &cmd);
    bool startCardAuction(Player &seller, const QString &card);
    void startAuction(Player &p);
    void finishAuction();
    void bondDraw(Player &p, const QList<Money> &prizes, const QString &kind, bool mayBuy);
    void runBondDraw(const QList<Money> &prizes, const QString &kind);
    void payGratuity(Player &p);
    void payBankDividends(Player &p, const QList<int> &exceptPercents = {}, bool returnFreeShare = true);
    void payDividendToOthers(Player &p, int stockPercent, int percent, const QJsonObject &context);
    void sellToBank(Player &p, int square, const QString &stock, Money amount, bool compulsory = false);
    // `context` goes into the event as it is, to tell why: the square
    // ("square") or the card's deck ("deck").
    void changeCash(Player &p, Money delta, const QString &reason, const QJsonObject &context = {});
    // Income from the bank; false (and nothing paid) in prison (rule i).
    bool bankPays(Player &p, Money amount, const QString &reason, const QJsonObject &context = {});
    // Returns what was paid.
    Money transfer(Player &from, Player *to, Money amount, const QString &reason, const QJsonObject &context = {});
    // How much of `amount` the player can pay, after selling to the bank if needed.
    // What `p` (a purse) pays of `amount`: the cash, raised first from the
    // deposit, loans and sales. For a player who settles their own debts,
    // the whole amount, in debt (GameState::debts) when cash is short.
    Money collect(Player &p, Money amount, const QString &reason, PlayerId to);
    void useReserves(Player &p, Money amount);
    // The loans and sales that bring `p`'s cash up to `amount`, smallest
    // first, mortgages before sales; as many as there are when they fall short.
    // `keep`: a square not to sell (the plot to be built on).
    QList<Offer> raisePlan(const Player &p, Money amount, int keep = 0) const;
    void applyRaisePlan(Player &p, const QList<Offer> &plan, Money amount);
    // Whether the player can pay `amount`, from cash or with loans and sales.
    bool canRaise(const Player &p, Money amount) const;
    // Drops the debts settled (or ended by bankruptcy); true if any.
    bool settleDebts();
    Result settleDebt(const Command &cmd);
    void declareBankrupt(Player &p);
    void checkShareVictory(Player &p);
    void endGame(PlayerId winner, const QString &reason);
    QList<int> rollDice();

    Board m_board;
    Deeds m_deeds;
    Deck m_finanstidningen;
    Deck m_borstips;
    Securities m_securities;
    Rules m_rules;
    QRandomGenerator m_rng;
    DiceProvider m_diceProvider;
    GameState m_state;
    QHash<PlayerId, Money> m_bids; // sealed: not part of the published state
    int m_prisonSquare = 0;
    int m_billSquare = 0;
    // Whether the last move came round past square 60 to square 1 (rule x).
    bool m_cameRound = false;
    bool m_noFinanstidningen = false; // "Alla ett steg": no Finanstidningen while moving
    QSet<PlayerId> m_ownDebts; // see setSettlesOwnDebts()
};

} // namespace finans
