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

    PlayerId addPlayer(const QString &name, const QString &marker, bool ai);
    Result start();
    Result apply(const Command &cmd);

    const GameState &state() const { return m_state; }
    const Board &board() const { return m_board; }
    const Rules &rules() const { return m_rules; }
    const Securities &securities() const { return m_securities; }
    const Deeds &deeds() const { return m_deeds; }
    // For tests that need a particular position; call refreshOffers() after changing it.
    GameState &stateForTesting() { return m_state; }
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
    // What the bank pays for a plot it buys back (rule b), before any loan is repaid.
    Money saleValue(int square) const;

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
    void movePlayer(Player &p, const QList<int> &path, const QString &reason);
    void moveTo(Player &p, int target, MoveDirection dir, const QString &reason, int depth);
    void resolveLanding(Player &p, int depth);
    void drawCard(Player &p, DeckType deck, int depth);
    void applyCardEffect(Player &p, const Card &card, int depth);
    bool canDoBusiness(const Player &p) const;
    QList<Offer> computePurchases(const Player &p) const;
    QList<Offer> computeBuilds(const Player &p) const;
    QList<Offer> computeLoans(const Player &p) const;
    QList<Offer> computeSales(const Player &p) const;
    bool canDeposit(const Player &p) const;
    bool canWithdraw(const Player &p) const;
    Result placeBid(const Command &cmd);
    void startAuction(Player &p);
    void finishAuction();
    void runBondDraw(const QList<Money> &prizes, const QString &kind);
    void payGratuity(Player &p);
    void payBankDividends(Player &p);
    void sellToBank(Player &p, int square, const QString &stock, Money amount);
    void changeCash(Player &p, Money delta, const QString &reason);
    void transfer(Player &from, Player *to, Money amount, const QString &reason);
    // How much of `amount` the player can pay, after selling to the bank if needed.
    Money collect(Player &p, Money amount);
    void raiseCash(Player &p, Money amount);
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
};

} // namespace finans
