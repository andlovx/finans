// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "boardlayout.h"
#include "gamerecords.h"
#include "core/board.h"
#include "core/cards.h"
#include "core/deeds.h"
#include "core/securities.h"
#include "core/state.h"
#include "net/discovery.h"
#include "net/gameclient.h"
#include "server/gameserver.h"

#include <QColor>
#include <QObject>
#include <QQmlEngine>
#include <QSet>
#include <QTranslator>
#include <QVariantList>

#include <functional>
#include <memory>
#include <vector>

namespace net = finans::net;

// Bridge between QML and the network layer. Every local player has its own
// GameClient connection to a server; for local games that server runs inside
// this process. The first client ("primary") feeds state and events to the UI.
class GameController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectionChanged)
    Q_PROPERTY(bool isHost READ isHost NOTIFY connectionChanged)
    Q_PROPERTY(bool hostingLan READ hostingLan NOTIFY connectionChanged)
    Q_PROPERTY(int serverPort READ serverPort NOTIFY connectionChanged)
    Q_PROPERTY(bool inGame READ inGame NOTIFY inGameChanged)
    // Single stepping (--step): computer players in games hosted here wait
    // for step() before each action; nextStep says what that action is,
    // or is empty while none waits.
    Q_PROPERTY(bool stepping READ stepping NOTIFY steppingChanged)
    Q_PROPERTY(QString nextStep READ nextStep NOTIFY nextStepChanged)
    // The lobby's seats: {name, marker, ai, clientId, level, keyed,
    // abandoned} as the server sends them, with keyHere (this computer can
    // take the seat) and canChange (this computer may change its piece).
    Q_PROPERTY(QVariantList lobbySeats READ lobbySeats NOTIFY lobbyChanged)
    // The lobby of a saved game: its players take their seats by name.
    Q_PROPERTY(bool lobbyResumed READ lobbyResumed NOTIFY lobbyChanged)
    // A saved game in the lobby that this computer was at the table of, but
    // whose save it did not see made: it may have been changed.
    Q_PROPERTY(bool saveAltered READ saveAltered NOTIFY lobbyChanged)
    // When a game hosted elsewhere is over: what the fair play check found
    // (core/fairplay.h), and whether it was fair. Empty until then.
    Q_PROPERTY(QString fairPlay READ fairPlay NOTIFY fairPlayChanged)
    Q_PROPERTY(bool fairPlayOk READ fairPlayOk NOTIFY fairPlayChanged)
    // A failed check, for its dialog: {event: "Event 829: rentDue" or "",
    // fields: [{name, seen, replayed}] (what differs, at most 20), file:
    // where the report is saved, or ""}. Empty when the check did not fail.
    Q_PROPERTY(QVariantMap fairPlayDetails READ fairPlayDetails NOTIFY fairPlayChanged)
    // The game can be saved (not once it is over): hosted here, or by its
    // host when it is played on another server.
    Q_PROPERTY(bool canSave READ canSave NOTIFY stateChanged)
    // The saved games, newest first: {file, name, saved, turn, lan,
    // players: [{name, marker, ai, level, local}]}.
    Q_PROPERTY(QVariantList savedGames READ savedGames NOTIFY savedGamesChanged)
    Q_PROPERTY(QVariantList discoveredServers READ discoveredServers NOTIFY discoveredServersChanged)

    Q_PROPERTY(QVariantList players READ players NOTIFY stateChanged)
    Q_PROPERTY(int playerCount READ playerCount NOTIFY playerCountChanged)
    Q_PROPERTY(int currentPlayerId READ currentPlayerId NOTIFY stateChanged)
    Q_PROPERTY(QString phase READ phase NOTIFY stateChanged)
    Q_PROPERTY(QVariantList lastDice READ lastDice NOTIFY stateChanged)
    Q_PROPERTY(int pendingSquare READ pendingSquare NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap owners READ owners NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap buildings READ buildings NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap mortgages READ mortgages NOTIFY stateChanged)
    // What the current player may buy from the bank, and where they may build.
    Q_PROPERTY(QVariantList purchases READ purchases NOTIFY stateChanged)
    // House rule: this turn's bank purchases the current player at this
    // computer may still undo, by key ("plot:17", "stock:<id>", "bond:<id>",
    // as bankDeal gives them).
    Q_PROPERTY(QStringList undoable READ undoable NOTIFY stateChanged)
    Q_PROPERTY(QVariantList builds READ builds NOTIFY stateChanged)
    Q_PROPERTY(QVariantList loans READ loans NOTIFY stateChanged)
    // A player at this computer who could not pay (GameState::debts), or
    // empty: {player, name, owed, text, plan: [{kind, text, price}],
    // planTotal}. The game waits until loans or sales bring the cash back.
    Q_PROPERTY(QVariantMap debt READ debt NOTIFY stateChanged)
    // Someone, here or elsewhere, is settling a debt: the game waits.
    Q_PROPERTY(bool debtsOpen READ debtsOpen NOTIFY stateChanged)
    Q_PROPERTY(QVariantList sales READ sales NOTIFY stateChanged)
    // Who the bank window is for: the current player at this computer, or out
    // of turn the player at this computer (loans and sales at any time, rule
    // b); -1 if nobody here.
    Q_PROPERTY(int bankPlayer READ bankPlayer NOTIFY stateChanged)
    // The order of play, drawn by lot: player ids.
    Q_PROPERTY(QVariantList turnOrder READ turnOrder NOTIFY stateChanged)
    Q_PROPERTY(bool canDeposit READ canDeposit NOTIFY stateChanged)
    Q_PROPERTY(bool canWithdraw READ canWithdraw NOTIFY stateChanged)
    // Bond auction: the first player at this computer who still has to bid, or -1.
    Q_PROPERTY(int localBidder READ localBidder NOTIFY stateChanged)
    Q_PROPERTY(QString auctionBondNumbers READ auctionBondNumbers NOTIFY stateChanged)
    Q_PROPERTY(double auctionMinimum READ auctionMinimum NOTIFY stateChanged)
    // A card a player auctions ("Fängelsefri"): its title and the seller; empty if none.
    Q_PROPERTY(QString auctionCard READ auctionCard NOTIFY stateChanged)
    Q_PROPERTY(int auctionSeller READ auctionSeller NOTIFY stateChanged)
    // A decision waiting for a player at this computer (not a computer
    // player): kind, player, title, text and options [{id, label}]; empty if none.
    Q_PROPERTY(QVariantMap choice READ choice NOTIFY stateChanged)
    // The Finanstidningen headline lying face up: title and text; empty if none.
    Q_PROPERTY(QVariantMap headline READ headline NOTIFY stateChanged)
    // Entrance money waiting on the amusement places: square -> amount.
    Q_PROPERTY(QVariantMap pools READ pools NOTIFY stateChanged)
    Q_PROPERTY(bool localTurn READ localTurn NOTIFY stateChanged)
    Q_PROPERTY(int winnerId READ winnerId NOTIFY stateChanged)
    Q_PROPERTY(int diceCount READ diceCount NOTIFY stateChanged)

    Q_PROPERTY(QVariantList squares READ squares NOTIFY squaresChanged)
    Q_PROPERTY(QVariantMap boardExtras READ boardExtras NOTIFY squaresChanged)
    // How many times wider than high the board's units are shown ("Fill
    // window"); the squares are laid out to match (BoardLayout).
    Q_PROPERTY(qreal boardStretch READ boardStretch WRITE setBoardStretch NOTIFY squaresChanged)
    Q_PROPERTY(QVariantList markers READ markers CONSTANT)
    // The computer levels to choose from, weakest first: {id, label}
    Q_PROPERTY(QVariantList aiLevels READ aiLevels NOTIFY languageChanged)
    Q_PROPERTY(QString defaultAiLevel READ defaultAiLevel CONSTANT)
    Q_PROPERTY(QStringList log READ log NOTIFY logChanged)
    // Chat messages, oldest first: {id, from, fromName, text, to, toNames, color, own}
    Q_PROPERTY(QVariantList chat READ chat NOTIFY chatChanged)
    // The player chat is sent as from this screen, or -1 (a spectator).
    Q_PROPERTY(int chatSender READ chatSender NOTIFY stateChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    // The languages to choose from: [{code, name}], each name in its own
    // language.
    Q_PROPERTY(QVariantList languages READ languageList CONSTANT)

public:
    explicit GameController(QObject *parent = nullptr);
    ~GameController() override;

    // Needed for runtime language switching (QQmlEngine::retranslate()).
    void attachEngine(QQmlEngine *engine);
    // Use the language saved last time, and save it whenever it changes.
    // Off by default (tests, screenshot runs): the language follows the system.
    void rememberLanguage();

    QString status() const { return m_status; }
    bool connected() const;
    bool isHost() const;
    bool hostingLan() const { return m_server && m_lan; }
    int serverPort() const { return m_server ? m_server->port() : 0; }
    bool inGame() const { return m_inGame; }
    QVariantList lobbySeats() const { return m_lobbySeats; }
    bool lobbyResumed() const { return m_lobbyResumed; }
    bool saveAltered() const { return m_saveAltered; }
    QString fairPlay() const { return m_fairPlay; }
    bool fairPlayOk() const { return m_fairPlayOk; }
    QVariantMap fairPlayDetails() const { return m_fairPlayDetails; }
    bool canSave() const;
    QVariantList savedGames() const { return m_savedGames; }
    QVariantList discoveredServers() const { return m_discovered; }

    QVariantList players() const { return m_players; }
    int playerCount() const { return static_cast<int>(m_players.size()); }
    int currentPlayerId() const { return m_state.currentPlayerId(); }
    QString phase() const;
    QVariantList lastDice() const;
    int pendingSquare() const { return m_state.pendingSquare; }
    QVariantMap owners() const;
    QVariantMap buildings() const;
    QVariantMap mortgages() const;
    QVariantList purchases() const;
    QStringList undoable() const;
    QVariantList builds() const;
    QVariantList loans() const;
    QVariantList sales() const;
    int bankPlayer() const;
    QVariantMap debt() const;
    bool debtsOpen() const { return !m_state.debts.isEmpty(); }
    finans::PlayerId localDebtor() const;
    QList<finans::Offer> bankOffers(bool loans) const;
    QVariantList turnOrder() const;
    QString auctionCard() const { return m_state.auctionCard.isEmpty() ? QString() : cardTitle(m_state.auctionCard); }
    int auctionSeller() const { return m_state.auctionSeller; }
    bool canDeposit() const { return localTurn() && m_state.canDeposit; }
    bool canWithdraw() const { return localTurn() && m_state.canWithdraw; }
    int localBidder() const;
    QString auctionBondNumbers() const; // "4, 7, 11": the winner picks one
    double auctionMinimum() const { return static_cast<double>(m_state.auctionMinimum); }
    QVariantMap choice() const;
    QVariantMap headline() const;
    QVariantMap pools() const;
    bool localTurn() const;
    int winnerId() const { return m_state.winner; }
    int diceCount() const;

    QVariantList squares() const;
    QVariantMap boardExtras() const { return m_layout.extras(); }
    qreal boardStretch() const { return m_boardStretch; }
    void setBoardStretch(qreal stretch);
    QVariantList markers() const;
    QVariantList aiLevels() const;
    QString defaultAiLevel() const;
    Q_INVOKABLE QString aiLevelName(const QString &level) const;
    QStringList log() const { return m_log; }
    QVariantList chat() const { return m_chat; }
    int chatSender() const;
    QString language() const { return m_language; }
    QVariantList languageList() const;
    void setLanguage(const QString &language);

    // Lobby / connection
    // Games hosted by this app (local or LAN) append their server log here.
    void setLogFile(const QString &path) { m_logFile = path; }
    bool stepping() const { return m_stepping; }
    void setStepping(bool on);
    QString nextStep() const { return m_nextStep; }
    Q_INVOKABLE void step();

    Q_INVOKABLE void startLocalGame(const QVariantList &seats, bool lan, int port);
    Q_INVOKABLE void joinGame(const QString &host, int port, const QString &name, const QString &marker);
    Q_INVOKABLE void addAiPlayer(const QString &name, const QString &marker, const QString &level = {});
    Q_INVOKABLE void startGame();
    // In the lobby: seat `seat` takes the free piece `marker` (see canChange
    // in lobbySeats).
    Q_INVOKABLE void changeMarker(int seat, const QString &marker);
    Q_INVOKABLE void leaveGame();
    // A failed fair play check: its details as text on the clipboard, and
    // the folder of its report in the system's file manager.
    Q_INVOKABLE void copyFairPlayDetails() const;
    // For the About dialog: {version, qt, system, cpu, build, protocol,
    // saveFile}. cpu is what the computer is, build what Finans was built for.
    Q_INVOKABLE QVariantMap aboutInfo() const;
    // The same as text, in English for bug reports, on the clipboard.
    Q_INVOKABLE void copyAboutInfo() const;
    Q_INVOKABLE void showFairPlayFile() const;
    Q_INVOKABLE void refreshServers();

    // Saved games, in the app's data folder ("saves"). The game hosted here
    // (a local or LAN game) can be saved, and the host of a game on another
    // server asks that server for it. saveGame() returns an error message,
    // or nothing; saveFinished() tells when the save is stored, or not.
    Q_INVOKABLE QString saveGame(const QString &name);
    Q_INVOKABLE QString defaultSaveName() const;
    Q_INVOKABLE void refreshSavedGames();
    Q_INVOKABLE void deleteSavedGame(const QString &file);
    // Plays a saved game on: on this computer, every player who is not a
    // computer at this computer; hosted on the network, the players who
    // were at this computer here, the others joining by name. False, with
    // the reason in status, if the game cannot be loaded.
    Q_INVOKABLE bool loadSavedGame(const QString &file, bool lan, int port);
    // In the lobby of a saved game hosted here: a seat still empty is
    // played at this computer.
    Q_INVOKABLE void takeSeat(const QString &name);

    // Turn actions (routed to the connection that controls the current player)
    Q_INVOKABLE void rollDice();
    // square 0: the square on offer (the Sports cabin).
    Q_INVOKABLE void buyProperty(int square = 0);
    Q_INVOKABLE void buyStock(const QString &stock);
    // `raise`: take the suggested loans and sales first (rule b).
    Q_INVOKABLE void build(int square, bool raise = false);
    Q_INVOKABLE void buyBond(const QString &bond);
    Q_INVOKABLE void deposit(double amount);
    Q_INVOKABLE void withdraw(double amount);
    Q_INVOKABLE void mortgage(int square);
    // Takes the loans and sales suggested for the debt.
    Q_INVOKABLE void settleDebt();
    Q_INVOKABLE void redeem(int square);
    Q_INVOKABLE void sellPlot(int square);
    Q_INVOKABLE void sellStock(const QString &stock);
    // House rule: the bank takes back a purchase made this turn (undoable).
    Q_INVOKABLE void undoPurchase(const QString &key);
    // Bids come from any player, not only the one whose turn it is.
    Q_INVOKABLE void placeBid(int playerId, double amount);
    // Site permits may be sold to another player (rule h): the player at this
    // computer bids for one, its owner decides. The Börstips "Fängelsefri" is
    // sold to the highest bidder.
    Q_INVOKABLE void bidForPermit(const QString &permit, int seller, double price);
    Q_INVOKABLE void auctionCard(const QString &card);
    // Answers the pending choice, for the player it belongs to.
    // With raise, an option the player cannot pay for from cash first takes
    // the loans and sales the choice suggests (its plan).
    Q_INVOKABLE void choose(const QString &option, bool raise = false);
    Q_INVOKABLE void declineProperty();
    Q_INVOKABLE void endTurn();
    // To everyone when `to` is empty, else to those players only.
    Q_INVOKABLE void sendChat(const QString &text, const QVariantList &to = {});
    // The board still shows what happened (a dialog, the dice, a walk): the
    // computer players wait on the server until it is done.
    Q_INVOKABLE void setBoardBusy(bool busy);
    // A menu dialog is open (save, leave, quit): the server's news waits
    // and so do the computer players, until it is closed.
    Q_INVOKABLE void setPaused(bool paused);

    // Helpers for QML
    Q_INVOKABLE QString formatMoney(double amount) const;
    Q_INVOKABLE QVariantMap square(int number) const;
    // Rule s: the percent off the rent with a building on `square` that
    // `playerId` gets for the shares in it they own (a cartel member: the
    // director's).
    Q_INVOKABLE int shareDiscount(int square, int playerId) const;
    // All about one company's shares, for the share card: name, the squares
    // they count for (rule s), and each certificate with its face value,
    // dividend, buy-back price and holder. Takes a company or a share id.
    Q_INVOKABLE QVariantMap shareInfo(const QString &companyOrStock) const;
    // The cards of a deck ("finanstidningen" or "borstips") in printed
    // order, to browse: {title, text}. Not the game's pile, nor its order.
    Q_INVOKABLE QVariantList deckCards(const QString &deck) const;
    // What happens on a square, from the rule sheet, as paragraphs for the
    // square's details: what landing there does, with its amounts, and
    // what the bank squares allow. Not the game's state.
    Q_INVOKABLE QStringList squareRules(int number) const;
    // All about one bond, for the bond card: number, face value, holder and
    // the small draw's prizes (rule t).
    Q_INVOKABLE QVariantMap bondInfo(const QString &bond) const;
    Q_INVOKABLE QVariantMap player(int id) const;
    // Everything a player owns: plots (with houses), shares and bonds grouped by
    // type, site permits, cash, bank deposit and value totals.
    Q_INVOKABLE QVariantMap assets(int id) const;
    // The printed rule sheet in the current language, as HTML with spacing
    // between paragraphs (Qt's own Markdown rendering has none), its headings
    // in `headingColor` when one is given.
    Q_INVOKABLE QString rulesText(const QColor &headingColor = {}) const;
    // A picture of the piece seen from the side, facing left.
    Q_INVOKABLE QString markerSource(const QString &marker) const;
    // A picture of the piece on the flat board, from straight above, facing
    // right: to be turned to its heading.
    Q_INVOKABLE QString markerTopSource(const QString &marker) const;
    // A picture of the piece on the tilted board, seen from 52 degrees above,
    // turned to the nearest quarter of `heading` (degrees on the board: 0
    // right, 90 down).
    Q_INVOKABLE QString markerViewSource(const QString &marker, double heading) const;
    // A picture of a building (house, shop or factory): from straight above
    // facing down the board (top, to be turned to its heading), or seen from
    // 52 degrees above, turned to the nearest quarter of `heading` (0: its
    // front faces down the board).
    Q_INVOKABLE QString buildingSource(const QString &kind, double heading, bool top) const;
    Q_INVOKABLE QColor markerColor(const QString &marker) const;
    Q_INVOKABLE QString squareName(int number) const;
    Q_INVOKABLE QString squareLabel(int number) const;

signals:
    void statusChanged();
    void connectionChanged();
    void inGameChanged();
    void lobbyChanged();
    void fairPlayChanged();
    void discoveredServersChanged();
    void stateChanged();
    void playerCountChanged();
    void logChanged();
    // One new line of the game's events worth the status bar (also added
    // to log); routine ones, such as rolls and moves, are left out.
    void logAppended(const QString &line);
    // A deal with the bank (a purchase, loan, repayment, sale, deposit or
    // withdrawal): what it was, for the bank's receipt, and how much the
    // player's cash changed by. key: a purchase's key (see undoable), else
    // empty.
    void bankDeal(int playerId, const QString &what, double change, const QString &key);
    // A purchase undone (undoPurchase): its key and the money back.
    void purchaseUndone(int playerId, const QString &key, double refund);
    void steppingChanged();
    void nextStepChanged();
    void chatChanged();
    void languageChanged();
    // The squares' texts or their places on the board.
    void squaresChanged();
    void savedGamesChanged();

    // A sound for an event (Sounds::play), told in order with the
    // animations (BoardView); the dice are heard as diceRolled comes.
    void soundCue(const QString &name);

    // Fine-grained events for animation
    void playerMoved(int playerId, const QVariantList &path, const QString &reason);
    void diceRolled(int playerId, const QVariantList &dice);
    void cardDrawn(int playerId, const QString &deck, const QString &title, const QString &text);
    // A bond draw (rule t): "great" or "small", the dice, the three winning
    // numbers, their prizes, who holds each (-1: no one) and whether that
    // holder is in prison, and so gets no prize (rule i).
    void bondDrawn(const QString &kind, const QVariantList &dice, const QVariantList &numbers,
                   const QVariantList &prizes, const QVariantList &winners, const QVariantList &inPrison);
    // The gratuity on entering the bank (rule o): the throw, what it pays,
    // the "Goda tider" bonus in that, and whether "Dåliga tider" counts the
    // lowest die only.
    void gratuityPaid(int player, const QVariantList &dice, double amount, double bonus, bool lowestDieOnly);
    // What happened to a player that they did not choose, and why (for a
    // player not at this computer, only on their own turn): what a
    // square or a card made them pay (not a payment they chose, such as a
    // ticket), what they were paid, what they got or lost (a share, a site
    // permit, ...), prison; and what a player not here bought or built.
    // One for each player and `kind` ("paid", "received", "gained",
    // "returned", "lost", "prison", "bought", "built") per command: the
    // cause (a square or a deck); `intro`, told to the player, "you" when
    // `you`, a person at this computer ("Bertil landed on Kapplöpningsbana,
    // so you must pay 300 kr."); what each was for, without naming the
    // player ({text, amount, detail}, amount 0 when not money: "Rent to
    // Bertil for Strandvägen (with a house)"; detail: how a card's charge
    // adds up, or empty); and the total. A payment that leaves a person here in
    // debt is told by the debt dialog instead (debt: cause, intro, lines).
    // cashLeft: the player's cash once it is all done, -1 when not yet known
    // (told before a card or draw); the screen may still show the cash before.
    void noticeDue(int player, const QString &kind, bool you, const QString &title, const QString &cause,
                   const QString &intro, const QVariantList &lines, double total, double cashLeft);
    void notify(const QString &text);
    // `error` is empty when the game is saved.
    void saveFinished(const QString &error);

private:
    struct Pending {
        QString name;
        QString marker;
        bool ai = false;
        QString level; // computer players
    };

    bool openServer(bool lan, int port);
    QString savesFolder() const;
    GameRecords records() const;
    net::GameClient *primary() const;
    net::GameClient *clientFor(finans::PlayerId id) const;
    net::GameClient *chatClient() const;
    void onChat(const QJsonObject &message);
    void sendFor(finans::CommandType type, const QJsonObject &args = {});
    void sendAs(finans::PlayerId id, finans::CommandType type, const QJsonObject &args = {});
    QString bondName(const QString &id) const;
    enum class BuildingPhrase { With, On, Rent };
    // What the owner of `square` earns from it now: the rent, with the
    // building if one stands there, or a traffic place's ticket or an
    // amusement place's entrance; empty if nothing.
    QString incomeText(int square) const;
    QString buildingPhrase(const QString &building, BuildingPhrase phrase, const QString &arg = {}) const;
    // Which rent of its deed a plot has now: "with a house" or "no building".
    QString rentBasis(int square) const;
    QString stockName(const QString &id) const;
    // The deed that applies to a square: Koncernen's for 41–43 while it is owned.
    const finans::Deed *deedAt(int square) const;
    QString deedName(const finans::Deed *deed) const;
    // What a plot is worth: its price, and the building's cost if built on.
    finans::Money plotValue(int square) const;
    // Everything a player has, as the assets popup totals it: cash, deposit,
    // plots and buildings at cost, shares and bonds at face value, less loans
    // and bills.
    finans::Money netWorth(const finans::Player &p) const;
    // A computer player's level from the lobby seats: level, levelName, levelRank (1-4).
    void addLevel(QVariantMap &map, int id, bool ai) const;
    QString cardTitle(const QString &id) const;
    // A drawn card's title or text ("title", "text") in the language chosen.
    QString drawnCardText(const QJsonObject &ev, const QString &field) const;
    void connectClient(net::GameClient *client, bool isPrimary);
    void connectNextLocal();
    void setStatus(const QString &status);
    void setInGame(bool inGame);
    void onLobby(const QJsonObject &lobby);
    void onAudit(const QJsonObject &audit);
    void onState(const QJsonObject &state);
    void onEvent(const QJsonObject &event);
    // What the server sends waits its turn: an event or state is taken up
    // only while the board shows nothing, so that what a landing does
    // comes after the throw and the walk, and the state it leads to (the
    // money, a bankruptcy) after its notices have been seen.
    struct Incoming {
        bool isState = false;
        bool flushed = false; // a state whose notices have been told
        QJsonObject data;
    };
    QList<Incoming> m_inbox;
    bool m_boardBusy = false;
    bool m_paused = false;
    bool m_draining = false;
    bool m_sentBusy = false;
    // What waits for the state that follows: log lines and bank deals.
    QList<std::function<void()>> m_held;
    void receive(bool isState, const QJsonObject &data);
    void drain();
    void releaseHeld();
    void sendBusyState();
    void appendLog(const QString &line, bool forStatus = true);
    QString describeEvent(const QJsonObject &event) const;
    QString paymentText(const QJsonObject &event) const;
    QString paymentItem(const QJsonObject &event, bool received) const;
    QString soundFor(const QJsonObject &event) const;
    void reportBankDeal(const QJsonObject &event);
    // A command in words, for the step button: "AI 2: buy Kyrkogatan".
    QString describeCommand(const QJsonObject &command) const;
    // The title, text and labelled options of a choice.
    QVariantMap choiceTexts(const finans::Choice &c) const;
    QString playerName(int id) const;
    QString reasonText(const QString &reason) const;
    QVariantList planList(const QList<finans::Offer> &plan, finans::Money *total) const;
    void applyLanguage();

    QQmlEngine *m_engine = nullptr;
    // Stores a save file under Saved games; returns an error message, or nothing.
    QString storeSave(QJsonObject save);
    bool m_rememberLanguage = false;
    QTranslator m_translator;
    QString m_language;

    finans::Board m_board;
    finans::Deeds m_deeds;
    finans::Deck m_finanstidningen;
    finans::Deck m_borstips;
    finans::Securities m_securities;
    BoardLayout m_layout;
    qreal m_boardStretch = 1;

    std::unique_ptr<finans::server::GameServer> m_server;
    QString m_logFile;
    bool m_stepping = false;
    QString m_nextStep;
    std::vector<std::unique_ptr<net::GameClient>> m_clients; // [0] is primary
    QList<Pending> m_pendingLocal;
    QList<Pending> m_pendingAi;
    bool m_autoStart = false;
    bool m_lan = false;
    quint16 m_serverPort = 0;

    net::DiscoveryBrowser m_browser;
    QVariantList m_discovered;

    QString m_status;
    bool m_inGame = false;
    QVariantList m_lobbySeats;
    bool m_lobbyResumed = false;
    // The piece asked for in joinGame(), until the lobby shows the seat.
    QString m_wantedMarker;
    bool m_saveAltered = false;
    QString m_fairPlay;
    bool m_fairPlayOk = false;
    QVariantMap m_fairPlayDetails;
    QString m_fairPlayText; // the details, to copy
    bool m_savePending = false; // waiting for the server's save file
    QVariantList m_savedGames;
    finans::GameState m_state;
    QVariantList m_players;
    QStringList m_log;
    // What happened to the players, told by noticeDue once the state it
    // leads to comes.
    struct Notice {
        int player; // whom it concerns: who paid, was paid, got or lost
        QString kind; // as noticeDue's
        QString cause;
        QString item; // what it was (paymentItem), or for "prison" a sentence
        double amount; // 0: not money
        int actor; // whose turn it was
        bool byCard; // a card's, not a square's
        // Between two players ("pays", "gets"): the other, and the item as
        // they see it.
        int other;
        QString otherItem;
        // A ticket the owner sold to the player on the square, who had no
        // choice (rule f).
        bool forcedTicket = false;
        // More than the payer had (rule u): what was owed, then bankrupt.
        double owed = 0;
        bool rent = false;
        // Rent with a discount for the payer's shares in the square (rule s).
        int discountPercent = 0;
        // How a card's charge adds up (chargeDetail), shown under the line.
        QString detail = {};
    };
    QList<Notice> m_notices;
    void noteEvent(const QJsonObject &ev);
    // `midway`: before a card, draw or gratuity, ahead of the state.
    // `next`: the state they lead to, if not yet the one shown.
    void flushNotices(bool midway = false, const finans::GameState *next = nullptr);
    QSet<int> m_newDebtors; // in debt by an event since the last state
    // The vehicles players travel in by the events since the last state
    // (a ticket bought, a vehicle returned at the bank), before it says so.
    QHash<int, QString> m_eventVehicles;
    // The bids of persons here in the auction going on (secret, so only
    // known here): for telling them the result when they do not win.
    QMap<int, finans::Money> m_myBids;
    int m_rentDiscount = 0; // from rentDue, for the rent paid next
    // What the latest square landed on or card drawn makes happen, for an
    // event that does not say: {cause, byCard}.
    QString m_cause;
    bool m_causeByCard = false;
    // The card behind what follows, for chargeDetail.
    QString m_causeCard;
    // How the charge of the card `m_causeCard` adds up for `player`, one line
    // per kind of building or share ("Houses: 3 × 2 000 kr"); empty when it
    // is not one charged per building or share.
    QString chargeDetail(const QString &reason, int player) const;
    // A person playing at this computer (not the computer).
    bool personHere(int id) const;
    // Why a person here is in debt: the payments that led to it, shown in
    // the debt dialog in place of the notice dialog, by player.
    struct DebtCause {
        QString cause;
        QString intro;
        QVariantList lines;
    };
    QHash<int, DebtCause> m_debtCauses;
    QVariantList m_chat;
    QSet<int> m_chatIds; // copies of a message reach every local player's connection
};
