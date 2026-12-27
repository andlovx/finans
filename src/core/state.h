// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/types.h"

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QStringList>

#include <vector>

namespace finans {

struct Player {
    PlayerId id = NoPlayer;
    QString name;
    QString marker; // e.g. "car_blue"
    bool ai = false;

    int position = 1;
    Money cash = 0;
    Money deposit = 0; // insatt kapital i banken
    int depositLap = -1; // laps when money was last deposited (rule m), -1: never
    int skipTurns = 0;
    int laps = 0;
    bool bankrupt = false;

    QStringList stocks;  // StockType ids, one entry per certificate
    QStringList bonds;   // BondType ids
    QStringList permits; // "A", "B"
    // Permits used this turn (rule h): they buy any number of plots or shares
    // this turn, then go back to the bank when it ends.
    QStringList permitsInUse;
    QStringList cards;   // cards kept in hand (the Börstips "Fängelsefri")

    // Rule f: a ticket for a vehicle (the traffic place's deed id) and what
    // it cost, for changing vehicle by paying the difference.
    QString vehicle;
    Money ticketPrice = 0;
    Money bail = 0;          // Börstips "Anhållen": returned on a double next throw
    Money bill = 0;          // Börstips "Växel": not yet due (square 60 not passed)
    Money billDue = 0;       // due on stopping on square 50
    bool prisonPending = false; // square 45: to prison when the turn ends (rule i)

    QJsonObject toJson() const;
    static Player fromJson(const QJsonObject &o);
};

// Something the current player may do now, worked out by the engine so that
// clients and computer players need not know the rules.
struct Offer {
    QString kind;      // plot, stock, bond, build, mortgage, redeem, sellPlot, sellStock
    int square = 0;    // plot and build
    QString stock;     // share id (stock, sellStock) or bond id (bond)
    QString building;  // build: house, shop or factory
    QString permit;    // "A" or "B" when the offer uses up that site permit (rule h)
    Money price = 0;

    QJsonObject toJson() const;
    static Offer fromJson(const QJsonObject &o);
};

// A decision the engine waits for (Phase::AwaitChoice). Kinds and options:
// - sellTicket (the owner of a traffic place): sell, refuse
// - buyTicket (the player on a traffic place): buy, refuse
// - harbourStep (a boat passenger after throwing): plus, minus
// - freeSteps (a car or train passenger in "Goda tider"): 1 ... 10
// - cabinShortcut (the owner on square 39): go, stay
// - moveDirection (Börstips and Finanstidningen cards): forward, back, stay
// - ownPlot (Börstips): the squares
// - bail (Börstips "Anhållen"): pay, prison
// - buyBond (square 60 in "Goda tider", the other players): the bank's bonds, skip
// - drawBond (squares 59 and the great draw, before the dice): the bonds, skip
// - pickBond (the bond auction's winner, who has paid): the bank's bonds
// - joinCartel (the players asked to form a cartel): join, stayOut
// - sellPermit (the owner of a site permit another player bids for): sell, refuse
// data holds what the client needs to describe the choice (square, price, ...);
// for the bond kinds `numbers` maps each bond id to its number.
struct Choice {
    QString kind;
    PlayerId player = NoPlayer;
    QStringList options;
    QJsonObject data;
    // When the chooser has too little cash for an option that costs money:
    // the loans and sales that would cover it, as the engine suggests them
    // (mortgage, sellPlot and sellStock offers, in order).
    QList<Offer> plan;

    // What an option costs the chooser: a ticket, a bond, bail; 0 if nothing.
    Money cost(const QString &option) const;
    // For a choice among bonds (drawBond, buyBond, pickBond): the option
    // whose number wins the most on average in a draw with these prizes
    // (data.numbers gives each bond's number); empty if there is none.
    QString bestBond(const QList<Money> &prizes) const;

    QJsonObject toJson() const;
    static Choice fromJson(const QJsonObject &o);
};

// A payment a player could not make from cash (GameEngine::setSettlesOwnDebts):
// it was made in full, and the player's cash is below zero until they take
// loans or sell to the bank. `plan` is the engine's suggestion: the loans
// and sales it would make, in order (mortgage, sellPlot and sellStock
// offers). The reason and creditor are those of the payment that started it.
struct Debt {
    PlayerId player = NoPlayer;
    QString reason;
    PlayerId to = NoPlayer; // NoPlayer: the bank
    QList<Offer> plan;

    QJsonObject toJson() const;
    static Debt fromJson(const QJsonObject &o);
};

// The cartel, an optional addition to the rules: players join against a
// leader; the director keeps the members' cash, shares and bonds and does all
// their business until the director has gone two laps.
struct Cartel {
    PlayerId director = NoPlayer;
    QList<PlayerId> members;   // the director included
    PlayerId target = NoPlayer;
    int startLaps = 0;         // the director's laps when it was formed
    Money salary = 0;          // the members' 1 000 kr each, held by the bank
    QList<int> plots;          // plots bought while it existed
    QList<int> buildings;      // squares built on while it existed
    bool used = false;         // one cartel per game
    bool dissolvePending = false;
    PlayerId inviting = NoPlayer;  // target of the invitation being answered
    QList<PlayerId> joined;        // who has said yes so far
    QList<PlayerId> offered;       // targets the players have been asked about

    bool active() const { return director != NoPlayer; }
    bool has(PlayerId id) const { return active() && members.contains(id); }

    QJsonObject toJson() const;
    static Cartel fromJson(const QJsonObject &o);
};

// House rule: a purchase from the bank this turn, which the buyer may undo
// for what it cost (GameEngine, CommandType::UndoPurchase) until the throw,
// while nothing depends on it. kind: plot, stock or bond; id: the share or
// bond. startedPermit: it was the first use of `permit` this turn, which
// then ends again with the last such purchase undone. cartelPlot: it put the
// plot in the cartel's list.
struct BankPurchase {
    QString kind;
    int square = 0;
    QString id;
    Money price = 0;
    QString permit;
    bool startedPermit = false;
    bool cartelPlot = false;

    QJsonObject toJson() const;
    static BankPurchase fromJson(const QJsonObject &o);
};

struct GameState {
    // std::vector rather than QList: the engine hands out references while it
    // emits signals, and implicit sharing could otherwise invalidate them.
    std::vector<Player> players;
    QMap<int, PlayerId> owners;  // square -> owner
    QMap<int, int> buildings;    // square -> 1 when built on (one building per plot)
    // The order of play (player ids), drawn by lot at the start; empty means
    // in order of id. currentIndex counts in it.
    QList<PlayerId> order;
    int currentIndex = 0;
    PlayerId playerAt(int index) const;
    Phase phase = Phase::Lobby;
    QList<int> lastDice;
    int turn = 0;
    int pendingSquare = 0; // square offered for purchase (Sports cabin)
    QList<int> turnSquares; // squares the current player passed or stopped on in the latest throw
    // House rule: plots bought and houses built this turn, not yet to be
    // mortgaged (see GameEngine::loanValue).
    QList<int> boughtThisTurn;
    QList<int> builtThisTurn;
    // The current player's bank purchases that may still be undone.
    QList<BankPurchase> undoable;
    QList<Offer> purchases; // what the current player may buy from the bank now
    QList<Offer> builds;    // where the current player may build now
    // By square, for a building the cash does not pay for: the loans and
    // sales that would (rule b).
    QMap<int, QList<Offer>> buildPlans;
    QList<Offer> loans;     // mortgages to take and (before throwing) to redeem
    QList<Offer> sales;     // what the bank buys back from the current player
    // Rule b: loans and sales open to the other players,
    // by player: mortgage, sellPlot and sellStock offers.
    QMap<PlayerId, QList<Offer>> bankDeals;
    bool canDeposit = false;
    bool canWithdraw = false;
    bool bondPurchase = false; // the current player may buy one bond this turn (rule a)
    QMap<int, Money> mortgages; // square -> loan, redeemed for the same amount
    // Bond auction (square 46): the bank's bonds, of which the winner picks
    // one by number, and who has still to bid.
    QStringList auctionBonds;
    QList<PlayerId> auctionBidders;
    Money auctionMinimum = 0;
    int auctionsLeft = 0; // more bonds to auction after this one (square 60, rule p)
    // Or a kept card a player sells to the highest bidder ("Fängelsefri"),
    // and the phase to go back to when the bidding is over.
    QString auctionCard;
    PlayerId auctionSeller = NoPlayer;
    Phase auctionReturn = Phase::AwaitEndTurn;
    // Decisions waiting, the first one is asked now; the phase to go back to.
    QList<Choice> choices;
    Phase resumePhase = Phase::AwaitEndTurn;
    // Players in debt: the game waits until they have settled it.
    QList<Debt> debts;
    const Debt *debtOf(PlayerId id) const;
    // The Finanstidningen headline lying face up (rule d), or empty.
    QString headline;
    QMap<int, Money> pools; // rule g: entrance money waiting on an amusement place
    PlayerId groupOwner = NoPlayer; // rule v: owner of the Koncernen deed (41–43)
    Cartel cartel;
    PlayerId winner = NoPlayer;

    Player *findPlayer(PlayerId id);
    const Player *findPlayer(PlayerId id) const;
    const Player *currentPlayer() const;
    PlayerId currentPlayerId() const;
    // The player the game waits for: the first bidder still to bid, the
    // player a choice belongs to, else the current player; NoPlayer when
    // the game has not started or is over.
    PlayerId actor() const;
    PlayerId ownerOf(int square) const { return owners.value(square, NoPlayer); }
    int activePlayerCount() const;

    QJsonObject toJson() const;
    static GameState fromJson(const QJsonObject &o);
};

} // namespace finans
