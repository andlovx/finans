// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/fairplay.h"

#include "core/command.h"
#include "core/engine.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>

#include <optional>

namespace finans::fairplay {

QString hash(const QByteArray &bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

namespace {
std::optional<QRandomGenerator> &testGenerator()
{
    static std::optional<QRandomGenerator> generator;
    return generator;
}
} // namespace

QByteArray randomBytes()
{
    quint32 words[8];
    if (testGenerator())
        testGenerator()->fillRange(words);
    else
        QRandomGenerator::system()->fillRange(words);
    return QByteArray(reinterpret_cast<const char *>(words), sizeof words);
}

void setTestSeed(quint32 seed)
{
    testGenerator().emplace(seed);
}

QByteArray seed(const QByteArray &secret, const QList<QByteArray> &contributions)
{
    QCryptographicHash h(QCryptographicHash::Sha256);
    h.addData(secret);
    for (const QByteArray &c : contributions)
        h.addData(c);
    return h.result();
}

QString fingerprint(const QJsonObject &game)
{
    return hash(QJsonDocument(game).toJson(QJsonDocument::Compact));
}

namespace {
Check failed(Verdict verdict)
{
    Check c;
    c.verdict = verdict;
    return c;
}
} // namespace

Check verify(const QJsonObject &audit, const Record &record)
{
    const QByteArray secret = QByteArray::fromHex(audit.value(QStringLiteral("secret")).toString().toLatin1());
    if (secret.isEmpty() || hash(secret) != record.commitment)
        return failed(Verdict::WrongSecret);
    QList<QByteArray> contributions;
    for (const QJsonValue &v : audit.value(QStringLiteral("contributions")).toArray())
        contributions.append(QByteArray::fromHex(v.toString().toLatin1()));
    if (!record.contribution.isEmpty() && !contributions.contains(record.contribution))
        return failed(Verdict::ContributionMissing);

    // The game as it started, or as it was saved.
    const QJsonObject start = audit.value(QStringLiteral("start")).toObject();
    std::unique_ptr<GameEngine> engine;
    const bool resumed = start.contains(QStringLiteral("game"));
    if (resumed) {
        const QJsonObject game = start.value(QStringLiteral("game")).toObject();
        if (fingerprint(game) != record.fingerprint)
            return failed(Verdict::OtherSave);
        engine = GameEngine::restore(game.value(QStringLiteral("engine")).toObject(), 0);
    } else {
        if (!record.fingerprint.isEmpty())
            return failed(Verdict::OtherSave);
        engine = GameEngine::createDefault(Rules::fromJson(start.value(QStringLiteral("rules")).toObject()), 0);
        if (engine) {
            for (const QJsonValue &v : start.value(QStringLiteral("players")).toArray()) {
                const QJsonObject p = v.toObject();
                engine->addPlayer(p.value(QStringLiteral("name")).toString(), p.value(QStringLiteral("marker")).toString(),
                                  p.value(QStringLiteral("ai")).toBool());
            }
        }
    }
    if (!engine)
        return failed(Verdict::CannotReplay);
    engine->reseed(seed(secret, contributions));
    QList<QJsonObject> events;
    QObject::connect(engine.get(), &GameEngine::eventOccurred, [&events](const QJsonObject &e) { events.append(e); });

    // Then as the server did: who settles their own debts, the start, and
    // every command and change of hands in turn.
    const QJsonArray settles = audit.value(QStringLiteral("settles")).toArray();
    for (qsizetype i = 0; i < settles.size(); ++i)
        engine->setSettlesOwnDebts(static_cast<PlayerId>(i), settles.at(i).toBool());
    if (!resumed && !engine->start().ok)
        return failed(Verdict::CannotReplay);
    for (const QJsonValue &v : audit.value(QStringLiteral("steps")).toArray()) {
        const QJsonObject step = v.toObject();
        if (step.contains(QStringLiteral("command"))) {
            const std::optional<Command> cmd = Command::fromJson(step.value(QStringLiteral("command")).toObject());
            if (!cmd)
                return failed(Verdict::CannotReplay);
            engine->apply(*cmd);
        } else {
            const QJsonObject s = step.value(QStringLiteral("settles")).toObject();
            engine->setSettlesOwnDebts(s.value(QStringLiteral("player")).toInt(), s.value(QStringLiteral("on")).toBool());
        }
    }

    const qsizetype n = qMax(events.size(), record.events.size());
    for (qsizetype i = 0; i < n; ++i) {
        const QJsonObject seen = record.events.value(i);
        if (seen != events.value(i)) {
            const QString type = (seen.isEmpty() ? events.value(i) : seen).value(QStringLiteral("type")).toString();
            return {Verdict::EventsDiffer, static_cast<int>(i), type, seen, events.value(i)};
        }
    }
    if (const QJsonObject state = engine->state().toJson(); state != record.state) {
        Check c = failed(Verdict::StateDiffers);
        c.seen = record.state;
        c.replayed = state;
        return c;
    }
    return {};
}

QJsonObject report(const Check &check, const QJsonObject &audit, const Record &record)
{
    static const char *const verdicts[] = {"fair", "wrongSecret", "contributionMissing", "otherSave",
                                           "cannotReplay", "eventsDiffer", "stateDiffers"};
    QJsonArray events;
    for (const QJsonObject &e : record.events)
        events.append(e);
    QJsonObject out{{QStringLiteral("verdict"), QLatin1StringView(verdicts[static_cast<int>(check.verdict)])},
                    {QStringLiteral("audit"), audit},
                    {QStringLiteral("record"),
                     QJsonObject{{QStringLiteral("commitment"), record.commitment},
                                 {QStringLiteral("contribution"), QString::fromLatin1(record.contribution.toHex())},
                                 {QStringLiteral("fingerprint"), record.fingerprint},
                                 {QStringLiteral("events"), events},
                                 {QStringLiteral("state"), record.state}}}};
    if (check.event >= 0) {
        out.insert(QStringLiteral("event"), check.event);
        out.insert(QStringLiteral("type"), check.type);
    }
    if (!check.seen.isEmpty() || !check.replayed.isEmpty()) {
        out.insert(QStringLiteral("seen"), check.seen);
        out.insert(QStringLiteral("replayed"), check.replayed);
    }
    return out;
}

} // namespace finans::fairplay
