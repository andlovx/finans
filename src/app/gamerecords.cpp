// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gamerecords.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>

namespace {
const QString Keys = QStringLiteral("keys");
const QString Fingerprints = QStringLiteral("fingerprints");
const QString Used = QStringLiteral("used");
} // namespace

QJsonObject GameRecords::read() const
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

void GameRecords::write(QJsonObject games) const
{
    // The games used longest ago go first.
    while (games.size() > MaxGames) {
        auto oldest = games.begin();
        for (auto it = games.begin(); it != games.end(); ++it) {
            if (it.value().toObject().value(Used).toString() < oldest.value().toObject().value(Used).toString())
                oldest = it;
        }
        games.erase(oldest);
    }
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile f(m_path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(games).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

void GameRecords::update(const QString &game, const std::function<void(QJsonObject &)> &change)
{
    if (game.isEmpty())
        return;
    QJsonObject games = read();
    QJsonObject record = games.value(game).toObject();
    change(record);
    record.insert(Used, QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    games.insert(game, record);
    write(games);
}

QString GameRecords::key(const QString &game, const QString &name) const
{
    return read().value(game).toObject().value(Keys).toObject().value(name.toLower()).toString();
}

void GameRecords::keepKey(const QString &game, const QString &name, const QString &key)
{
    if (key.isEmpty() || this->key(game, name) == key)
        return;
    update(game, [&](QJsonObject &record) {
        QJsonObject keys = record.value(Keys).toObject();
        keys.insert(name.toLower(), key);
        record.insert(Keys, keys);
    });
}

void GameRecords::keepFingerprint(const QString &game, const QString &fingerprint)
{
    // Every local player's connection hears of the same save.
    if (fingerprint.isEmpty() || sawSave(game, fingerprint))
        return;
    update(game, [&](QJsonObject &record) {
        QJsonArray prints = record.value(Fingerprints).toArray();
        prints.append(fingerprint);
        while (prints.size() > MaxFingerprints)
            prints.removeFirst();
        record.insert(Fingerprints, prints);
    });
}

bool GameRecords::knows(const QString &game) const
{
    return !game.isEmpty() && read().contains(game);
}

bool GameRecords::sawSave(const QString &game, const QString &fingerprint) const
{
    return read().value(game).toObject().value(Fingerprints).toArray().contains(fingerprint);
}
