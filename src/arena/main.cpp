// finans-arena: plays computer players of chosen levels against each other
// and reports how often each wins. Seats rotate from game to game so that no
// level gets the first throw more often; every game has its own seed, so a
// run can be repeated exactly.
//
//   finans-arena --players easy,normal,normal --games 1000

#include "ai/levels.h"
#include "core/engine.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>

#include <cmath>
#include <cstdio>

using namespace finans;

namespace {

struct Entry {
    QString level;
    int games = 0;
    int wins = 0;
};

struct Game {
    bool finished = false;
    PlayerId winner = NoPlayer;
    QString reason;
    int turns = 0;
    QString error;
};

Game play(const QList<ai::Level> &seats, const Rules &rules, quint32 seed, int maxCommands)
{
    Game result;
    auto engine = GameEngine::createDefault(rules, seed);
    if (!engine) {
        result.error = QStringLiteral("cannot create the engine");
        return result;
    }
    QList<std::shared_ptr<ai::AiStrategy>> players;
    for (int i = 0; i < seats.size(); ++i) {
        engine->addPlayer(QStringLiteral("%1 %2").arg(ai::toString(seats[i])).arg(i + 1), QStringLiteral("car_blue"), true);
        players.append(ai::createAi(seats[i], seed * 31 + static_cast<quint32>(i)));
    }
    QObject::connect(engine.get(), &GameEngine::eventOccurred, engine.get(), [&result](const QJsonObject &ev) {
        if (ev.value(QStringLiteral("type")).toString() == QLatin1StringView("gameOver"))
            result.reason = ev.value(QStringLiteral("reason")).toString();
    });
    if (const auto r = engine->start(); !r.ok) {
        result.error = r.error;
        return result;
    }
    for (int n = 0; n < maxCommands && engine->state().phase != Phase::GameOver; ++n) {
        const GameState &s = engine->state();
        const PlayerId id = s.phase == Phase::AwaitBids     ? s.auctionBidders.constFirst()
                            : s.phase == Phase::AwaitChoice ? s.choices.constFirst().player
                                                            : s.currentPlayerId();
        const auto cmd = players.at(id)->decide(s, engine->board(), id);
        if (!cmd) {
            result.error = QStringLiteral("player %1 had nothing to do in %2").arg(id).arg(toString(s.phase));
            return result;
        }
        if (const auto r = engine->apply(*cmd); !r.ok) {
            result.error = QStringLiteral("player %1: %2 refused: %3").arg(id).arg(toString(cmd->type), r.error);
            return result;
        }
    }
    result.finished = engine->state().phase == Phase::GameOver;
    result.winner = engine->state().winner;
    result.turns = engine->state().turn;
    return result;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("finans-arena"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Plays computer players against each other and reports how often each wins."));
    parser.addHelpOption();
    QCommandLineOption playersOpt(QStringLiteral("players"),
                                  QStringLiteral("The players' levels, comma separated (2-6 of: %1).")
                                      .arg(ai::levelIds().join(QStringLiteral(", "))),
                                  QStringLiteral("levels"), QStringLiteral("easy,normal"));
    QCommandLineOption gamesOpt(QStringLiteral("games"), QStringLiteral("Number of games."), QStringLiteral("n"),
                                QStringLiteral("500"));
    QCommandLineOption seedOpt(QStringLiteral("seed"), QStringLiteral("Seed of the first game; the others follow."),
                               QStringLiteral("seed"), QStringLiteral("1"));
    QCommandLineOption diceOpt(QStringLiteral("dice"), QStringLiteral("Number of dice (1 or 2)."), QStringLiteral("count"),
                               QStringLiteral("2"));
    QCommandLineOption maxOpt(QStringLiteral("max-commands"), QStringLiteral("A game still going after this many commands counts as unfinished."),
                              QStringLiteral("n"), QStringLiteral("50000"));
    parser.addOptions({playersOpt, gamesOpt, seedOpt, diceOpt, maxOpt});
    parser.process(app);

    QList<ai::Level> levels;
    for (const QString &id : parser.value(playersOpt).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const auto level = ai::levelFromString(id.trimmed());
        if (!level) {
            std::fprintf(stderr, "Unknown level '%s'\n", qPrintable(id));
            return 2;
        }
        levels.append(*level);
    }
    Rules rules;
    rules.diceCount = parser.value(diceOpt).toInt();
    if (levels.size() < rules.minPlayers || levels.size() > rules.maxPlayers) {
        std::fprintf(stderr, "Give %d to %d players\n", rules.minPlayers, rules.maxPlayers);
        return 2;
    }
    const int games = parser.value(gamesOpt).toInt();
    const quint32 firstSeed = parser.value(seedOpt).toUInt();
    const int maxCommands = parser.value(maxOpt).toInt();

    const int n = static_cast<int>(levels.size());
    QList<Entry> entries;
    for (ai::Level l : std::as_const(levels))
        entries.append({ai::toString(l)});
    QHash<QString, int> reasons;
    int unfinished = 0;
    int errors = 0;
    qint64 turns = 0;
    QElapsedTimer timer;
    timer.start();
    for (int g = 0; g < games; ++g) {
        // Seat i is played by entry (i + g) % n.
        QList<ai::Level> seats;
        for (int i = 0; i < n; ++i)
            seats.append(levels[(i + g) % n]);
        const quint32 seed = firstSeed + static_cast<quint32>(g);
        const Game r = play(seats, rules, seed, maxCommands);
        if (!r.error.isEmpty()) {
            ++errors;
            std::fprintf(stderr, "game %d (seed %u): %s\n", g, seed, qPrintable(r.error));
            continue;
        }
        for (int i = 0; i < n; ++i)
            ++entries[(i + g) % n].games;
        if (!r.finished) {
            ++unfinished;
            continue;
        }
        ++entries[(r.winner + g) % n].wins;
        ++reasons[r.reason];
        turns += r.turns;
    }
    const int finished = games - unfinished - errors;

    std::printf("%d games, %d players, %d dice, seeds %u-%u, %.1f s\n", games, n, rules.diceCount, firstSeed,
                firstSeed + static_cast<quint32>(games) - 1, timer.elapsed() / 1000.0);
    std::printf("\n  player        wins   win rate  (95 %%)\n");
    for (int i = 0; i < n; ++i) {
        const Entry &e = entries[i];
        const double p = e.games ? double(e.wins) / e.games : 0;
        const double margin = e.games ? 1.96 * std::sqrt(p * (1 - p) / e.games) : 0;
        std::printf("  %d %-10s %6d   %6.1f %%  ±%4.1f\n", i + 1, qPrintable(e.level), e.wins, 100 * p, 100 * margin);
    }
    std::printf("\n  a fair share would be %.1f %%\n", 100.0 / n);
    std::printf("  finished %d, unfinished %d, errors %d", finished, unfinished, errors);
    if (finished > 0)
        std::printf(", %.0f turns on average", double(turns) / finished);
    std::printf("\n");
    for (auto it = reasons.cbegin(); it != reasons.cend(); ++it)
        std::printf("  ended by %s: %d\n", qPrintable(it.key()), it.value());
    return errors > 0 ? 1 : 0;
}
