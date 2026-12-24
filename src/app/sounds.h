// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QSoundEffect;

// The game's sounds (resources/sounds, made by tools/make_sounds.py), played
// by name: dice, turn, buy, build, deal, pay, card, prison, free, prize,
// bankrupt and fanfare. Whether they are on is kept between runs
// ("sound/enabled"). Without Qt Multimedia at build time, or on a platform
// with no screen (offscreen), nothing plays and `available` is false.
class Sounds : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)

public:
    explicit Sounds(QObject *parent = nullptr);
    ~Sounds() override;

    bool available() const { return m_available; }
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    // Plays the sound, unless sounds are off or the same one has just
    // begun (several events at once).
    Q_INVOKABLE void play(const QString &name);

signals:
    void enabledChanged();

private:
    bool m_available = false;
    bool m_enabled = true;
    QHash<QString, QSoundEffect *> m_effects;
    QHash<QString, QElapsedTimer> m_started;
};
