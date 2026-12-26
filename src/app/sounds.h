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
// Sound that goes wrong is turned off for the rest of the run, so that it
// cannot hold up the game: a sound that fails to load or play, a warning
// from Qt Multimedia, or the flood of "QSocketNotifier: Invalid socket"
// that a broken audio connection gives. `available` then turns false.
class Sounds : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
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
    void availableChanged();

private:
    // Stops and drops every sound, for the rest of the run.
    void turnOff(const QString &why);
    static void watchMessages(QtMsgType type, const QMessageLogContext &context, const QString &message);

    bool m_available = false;
    bool m_enabled = true;
    QHash<QString, QSoundEffect *> m_effects;
    QHash<QString, QElapsedTimer> m_started;
};
