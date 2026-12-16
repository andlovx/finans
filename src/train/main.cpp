// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// finans-train: trains the value network the Hard computer level plays with.
//
// Each iteration plays a batch of games in parallel, records every position
// from every player's point of view, and then moves the network's estimate
// for each position towards its TD(lambda) return: a blend of what the
// network thinks of the positions that followed and how the game ended for
// that player (1 for the winner, 0 for the others and on going bankrupt).
// The first iterations ("warm-up") are games between the rule-based players,
// fast and sensible; after that the network plays itself, now and then
// against the rule-based players, exploring a little. Every few iterations
// it plays Normal in an arena; the best network so far is kept. With --rival
// it plays that network as Hard instead, so the kept network is the one that
// beats Hard best (how Expert's network is chosen).
//
//   finans-train --out resources/ai/hard.json

#include "ai/features.h"
#include "ai/levels.h"
#include "ai/network.h"
#include "ai/strategies/basicai.h"
#include "ai/strategies/neuralai.h"
#include "core/engine.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <memory>
#include <random>
#include <thread>
#include <vector>

using namespace finans;

namespace {

// A position as the network sees it, without the zeros.
struct Sparse {
    std::vector<quint16> index;
    std::vector<float> value;

    static Sparse from(const std::vector<float> &dense)
    {
        Sparse s;
        for (std::size_t i = 0; i < dense.size(); ++i) {
            if (dense[i] != 0.0f) {
                s.index.push_back(static_cast<quint16>(i));
                s.value.push_back(dense[i]);
            }
        }
        return s;
    }
    void toDense(std::vector<float> &dense, int size) const
    {
        dense.assign(static_cast<std::size_t>(size), 0.0f);
        for (std::size_t k = 0; k < index.size(); ++k)
            dense[index[k]] = value[k];
    }
};

// One player's positions through one game, and how it ended for them.
struct Trajectory {
    std::vector<Sparse> positions;
    float outcome = 0;
};

struct Settings {
    int hidden = 64;
    int gamesPerIteration = 64;
    int warmup = 30;          // iterations of rule-based games first
    double lambda = 0.98;
    double learningRate = 0.01;
    double explore = 0.05;
    double ruleBasedSeats = 0.25; // after the warm-up
    int rollSamples = 1;      // while training; the Hard level uses more
    int stride = 2;           // record every n-th position
    int maxCommands = 20000;
    int threads = 1;
};

std::shared_ptr<ai::AiStrategy> ruleBased(QRandomGenerator &rng)
{
    return ai::createAi(rng.generateDouble() < 0.3 ? ai::Level::Easy : ai::Level::Normal, rng.generate());
}

// The player being trained: the network guided by the rule-based player, as
// the Hard level plays.
std::shared_ptr<ai::AiStrategy> neural(const std::shared_ptr<const ai::ValueNetwork> &network, const Settings &settings,
                                       QRandomGenerator &rng)
{
    ai::NeuralAi::Options o;
    o.rollSamples = settings.rollSamples;
    o.explore = settings.explore;
    return std::make_shared<ai::NeuralAi>(network, o, rng.generate(), std::make_shared<ai::BasicAi>());
}

// Plays one game and returns every player's trajectory.
std::vector<Trajectory> playGame(const std::shared_ptr<const ai::ValueNetwork> &network, bool warmup,
                                 const Settings &settings, quint32 seed, const ai::FeatureEncoder &encoder)
{
    QRandomGenerator rng(seed);
    auto engine = GameEngine::createDefault(Rules(), seed);
    const int n = 2 + static_cast<int>(rng.bounded(3)); // 2-4 players
    QList<std::shared_ptr<ai::AiStrategy>> players;
    for (int i = 0; i < n; ++i) {
        engine->addPlayer(QStringLiteral("P%1").arg(i), QStringLiteral("car_blue"), true);
        if (warmup || rng.generateDouble() < settings.ruleBasedSeats)
            players.append(ruleBased(rng));
        else
            players.append(neural(network, settings, rng));
    }
    // Every so often a player has to think the game through from every
    // seat, so make sure at least one seat is the network after the warm-up.
    if (!warmup && std::none_of(players.cbegin(), players.cend(), [](const auto &p) { return p->name() == QLatin1StringView("neural"); }))
        players[0] = neural(network, settings, rng);
    engine->start();

    std::vector<Trajectory> out(static_cast<std::size_t>(n));
    std::vector<bool> done(static_cast<std::size_t>(n), false);
    const auto record = [&] {
        for (int p = 0; p < n; ++p) {
            if (!done[static_cast<std::size_t>(p)])
                out[static_cast<std::size_t>(p)].positions.push_back(Sparse::from(encoder.encode(*engine, p)));
        }
    };
    record();
    for (int step = 0; step < settings.maxCommands && engine->state().phase != Phase::GameOver; ++step) {
        const PlayerId id = engine->state().actor();
        const auto cmd = players.at(id)->decide(*engine, id);
        if (!cmd || !engine->apply(*cmd).ok)
            break;
        // A bankrupt player's game is over: 0.
        for (int p = 0; p < n; ++p) {
            if (!done[static_cast<std::size_t>(p)] && engine->state().players[static_cast<std::size_t>(p)].bankrupt) {
                done[static_cast<std::size_t>(p)] = true;
                out[static_cast<std::size_t>(p)].outcome = 0;
            }
        }
        if (step % settings.stride == 0)
            record();
    }
    const GameState &s = engine->state();
    for (int p = 0; p < n; ++p) {
        if (done[static_cast<std::size_t>(p)])
            continue;
        // A game that did not end shares the win among those still in it.
        out[static_cast<std::size_t>(p)].outcome = s.phase == Phase::GameOver ? (s.winner == p ? 1.0f : 0.0f)
                                                                              : 1.0f / static_cast<float>(s.activePlayerCount());
    }
    return out;
}

struct Score {
    double headsUp = 0; // win rate against one opponent: Normal, or the rival
    double threeWay = 0; // against two Normals, or the rival and a Normal (fair share 1/3)
    double total() const { return headsUp / 0.5 + threeWay / (1.0 / 3.0); }
};

// This network, played as Hard plays, against Normal, seats rotating. With a
// rival, against Hard playing the rival network: one on one, and with a Normal.
Score evaluate(const std::shared_ptr<const ai::ValueNetwork> &network, const std::shared_ptr<const ai::ValueNetwork> &rival,
               int games, int threads, quint32 seed)
{
    ai::setLevelNetwork(ai::Level::Hard, rival ? rival : network);
    Score score;
    for (int players : {2, 3}) {
        std::atomic<int> next = 0;
        std::atomic<int> wins = 0;
        std::vector<std::thread> workers;
        for (int t = 0; t < threads; ++t) {
            workers.emplace_back([&] {
                for (int g = next++; g < games; g = next++) {
                    const quint32 s = seed + static_cast<quint32>(g);
                    auto engine = GameEngine::createDefault(Rules(), s);
                    const int hardSeat = g % players;
                    QList<std::shared_ptr<ai::AiStrategy>> bots;
                    for (int i = 0; i < players; ++i) {
                        engine->addPlayer(QStringLiteral("P%1").arg(i), QStringLiteral("car_blue"), true);
                        const quint32 botSeed = s * 31 + static_cast<quint32>(i);
                        if (i == hardSeat && rival)
                            bots.append(std::make_shared<ai::NeuralAi>(network, ai::NeuralAi::Options{}, botSeed,
                                                                       std::make_shared<ai::BasicAi>()));
                        else if (i == hardSeat)
                            bots.append(ai::createAi(ai::Level::Hard, botSeed));
                        else
                            bots.append(ai::createAi(rival && i == (hardSeat + 1) % players ? ai::Level::Hard : ai::Level::Normal, botSeed));
                    }
                    engine->start();
                    for (int step = 0; step < 50000 && engine->state().phase != Phase::GameOver; ++step) {
                        const PlayerId id = engine->state().actor();
                        const auto cmd = bots.at(id)->decide(*engine, id);
                        if (!cmd || !engine->apply(*cmd).ok)
                            break;
                    }
                    if (engine->state().phase == Phase::GameOver && engine->state().winner == hardSeat)
                        ++wins;
                }
            });
        }
        for (std::thread &w : workers)
            w.join();
        (players == 2 ? score.headsUp : score.threeWay) = double(wins) / games;
    }
    return score;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("finans-train"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Trains the value network of the Hard computer level by self-play."));
    parser.addHelpOption();
    const auto option = [&parser](const char *name, const char *help, const char *value, const QString &def = {}) {
        QCommandLineOption o(QString::fromLatin1(name), QString::fromLatin1(help), QString::fromLatin1(value), def);
        parser.addOption(o);
        return o;
    };
    Settings st;
    st.threads = QThread::idealThreadCount();
    const auto outOpt = option("out", "Where to write the best network.", "file", QStringLiteral("hard.json"));
    const auto initOpt = option("init", "Go on training this network instead of a new one.", "file");
    const auto iterOpt = option("iterations", "Training iterations.", "n", QStringLiteral("300"));
    const auto gamesOpt = option("games", "Games per iteration.", "n", QString::number(st.gamesPerIteration));
    const auto warmOpt = option("warmup", "Iterations of rule-based games first.", "n", QString::number(st.warmup));
    const auto hiddenOpt = option("hidden", "Hidden units of a new network.", "n", QString::number(st.hidden));
    const auto lambdaOpt = option("lambda", "TD(lambda): 0 trusts the next estimate, 1 only the result.", "x", QString::number(st.lambda));
    const auto lrOpt = option("lr", "Learning rate.", "x", QString::number(st.learningRate));
    const auto exploreOpt = option("explore", "Chance of a random command in self-play.", "x", QString::number(st.explore));
    const auto evalEveryOpt = option("eval-every", "Play Normal (or the rival) every n iterations.", "n", QStringLiteral("10"));
    const auto rivalOpt = option("rival", "Keep the network that beats Hard playing this network best, not Normal.", "file");
    const auto evalGamesOpt = option("eval-games", "Games per evaluation and player count.", "n", QStringLiteral("400"));
    const auto threadsOpt = option("threads", "Games played at the same time.", "n", QString::number(st.threads));
    const auto seedOpt = option("seed", "Seed of the run.", "seed", QStringLiteral("1"));
    parser.process(app);

    st.gamesPerIteration = parser.value(gamesOpt).toInt();
    st.warmup = parser.value(warmOpt).toInt();
    st.hidden = parser.value(hiddenOpt).toInt();
    st.lambda = parser.value(lambdaOpt).toDouble();
    st.learningRate = parser.value(lrOpt).toDouble();
    st.explore = parser.value(exploreOpt).toDouble();
    st.threads = std::max(1, parser.value(threadsOpt).toInt());
    const int iterations = parser.value(iterOpt).toInt();
    const int evalEvery = std::max(1, parser.value(evalEveryOpt).toInt());
    const int evalGames = parser.value(evalGamesOpt).toInt();
    const quint32 seed = parser.value(seedOpt).toUInt();
    const QString out = parser.value(outOpt);

    auto probe = GameEngine::createDefault(Rules(), 1);
    const ai::FeatureEncoder encoder(*probe);
    ai::ValueNetwork network(encoder.size(), st.hidden, seed);
    if (parser.isSet(initOpt)) {
        QString error;
        auto loaded = ai::ValueNetwork::load(parser.value(initOpt), &error);
        if (!loaded || loaded->inputs() != encoder.size()) {
            std::fprintf(stderr, "Cannot go on from %s: %s\n", qPrintable(parser.value(initOpt)),
                         loaded ? "it does not fit the features" : qPrintable(error));
            return 2;
        }
        network = std::move(*loaded);
        st.warmup = 0;
    }
    std::shared_ptr<const ai::ValueNetwork> rival;
    if (parser.isSet(rivalOpt)) {
        QString error;
        auto loaded = ai::ValueNetwork::load(parser.value(rivalOpt), &error);
        if (!loaded || loaded->inputs() != encoder.size()) {
            std::fprintf(stderr, "Cannot play against %s: %s\n", qPrintable(parser.value(rivalOpt)),
                         loaded ? "it does not fit the features" : qPrintable(error));
            return 2;
        }
        rival = std::make_shared<const ai::ValueNetwork>(std::move(*loaded));
    }
    std::printf("features %d, hidden %d, %d games per iteration, %d threads\n", encoder.size(), network.hidden(),
                st.gamesPerIteration, st.threads);
    std::fflush(stdout);

    std::mt19937 shuffler(seed);
    double best = -1;
    QElapsedTimer total;
    total.start();
    std::vector<float> dense;
    for (int it = 1; it <= iterations; ++it) {
        QElapsedTimer timer;
        timer.start();
        const bool warmup = it <= st.warmup;
        const auto snapshot = std::make_shared<const ai::ValueNetwork>(network);

        // Play
        std::vector<std::vector<Trajectory>> games(static_cast<std::size_t>(st.gamesPerIteration));
        std::atomic<int> next = 0;
        std::vector<std::thread> workers;
        for (int t = 0; t < st.threads; ++t) {
            workers.emplace_back([&] {
                for (int g = next++; g < st.gamesPerIteration; g = next++)
                    games[static_cast<std::size_t>(g)] = playGame(snapshot, warmup, st, seed * 1000003u + static_cast<quint32>(it * 4096 + g), encoder);
            });
        }
        for (std::thread &w : workers)
            w.join();
        const qint64 playMs = timer.restart();

        // Targets: TD(lambda) returns from the network as it is now.
        struct Example {
            const Sparse *position;
            float target;
        };
        std::vector<Example> examples;
        for (const auto &game : games) {
            for (const Trajectory &t : game) {
                const std::size_t T = t.positions.size();
                if (T == 0)
                    continue;
                std::vector<float> targets(T);
                // Warm-up games teach from the results alone (lambda 1): the
                // untrained network's estimates are not worth blending in.
                const double lambda = warmup ? 1.0 : st.lambda;
                float g = t.outcome;
                targets[T - 1] = g;
                for (std::size_t k = T - 1; k-- > 0;) {
                    if (lambda < 1.0) {
                        t.positions[k + 1].toDense(dense, encoder.size());
                        const float next = network.evaluate(dense);
                        g = static_cast<float>((1 - lambda) * next + lambda * g);
                    }
                    targets[k] = g;
                }
                for (std::size_t k = 0; k < T; ++k)
                    examples.push_back({&t.positions[k], targets[k]});
            }
        }
        std::shuffle(examples.begin(), examples.end(), shuffler);

        // Learn
        double loss = 0;
        for (const Example &e : examples) {
            e.position->toDense(dense, encoder.size());
            const float before = network.train(dense, e.target, static_cast<float>(st.learningRate));
            loss += (before - e.target) * (before - e.target);
        }
        const qint64 learnMs = timer.restart();
        std::printf("iteration %d%s: %zu positions, error %.4f, play %.1f s, learn %.1f s\n", it, warmup ? " (warm-up)" : "",
                    examples.size(), examples.empty() ? 0.0 : loss / examples.size(), playMs / 1000.0, learnMs / 1000.0);
        std::fflush(stdout);

        if (it % evalEvery == 0 || it == iterations) {
            const auto current = std::make_shared<const ai::ValueNetwork>(network);
            const Score score = evaluate(current, rival, evalGames, st.threads, 900000u + seed);
            const bool better = score.total() > best;
            std::printf(rival ? "  against Hard: heads-up %.1f %% (fair 50), with a Normal %.1f %% (fair 33.3)%s, %.0f s\n"
                              : "  against Normal: heads-up %.1f %% (fair 50), three players %.1f %% (fair 33.3)%s, %.0f s\n",
                        100 * score.headsUp, 100 * score.threeWay, better ? ", best so far" : "",
                        timer.elapsed() / 1000.0);
            std::fflush(stdout);
            if (better) {
                best = score.total();
                QString error;
                const QJsonObject info{{QStringLiteral("iteration"), it},
                                       {QStringLiteral("headsUp"), score.headsUp},
                                       {QStringLiteral("threePlayers"), score.threeWay},
                                       {QStringLiteral("trained"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
                if (!network.save(out, info, &error))
                    std::fprintf(stderr, "Cannot save %s: %s\n", qPrintable(out), qPrintable(error));
            }
            network.save(out + QStringLiteral(".last"));
        }
    }
    std::printf("done in %.0f min; the best network is in %s\n", total.elapsed() / 60000.0, qPrintable(out));
    return 0;
}
