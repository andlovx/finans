// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "sounds.h"

#include <QGuiApplication>
#include <QSettings>
#include <QUrl>

#ifdef FINANS_HAVE_SOUND
#include <QSoundEffect>
#endif

namespace {
const QString EnabledKey = QStringLiteral("sound/enabled");
constexpr qint64 RepeatGapMs = 120;
} // namespace

Sounds::Sounds(QObject *parent)
    : QObject(parent)
{
    m_enabled = QSettings().value(EnabledKey, true).toBool();
#ifdef FINANS_HAVE_SOUND
    m_available = QGuiApplication::platformName() != QLatin1StringView("offscreen");
    if (!m_available)
        return;
    for (const char *name : {"dice", "turn", "buy", "build", "deal", "pay", "card", "prison", "free", "prize", "bankrupt", "fanfare"}) {
        auto *effect = new QSoundEffect(this);
        effect->setSource(QUrl(QStringLiteral("qrc:/finans/sounds/%1.wav").arg(QLatin1StringView(name))));
        effect->setVolume(0.8f);
        m_effects.insert(QString::fromLatin1(name), effect);
    }
#endif
}

Sounds::~Sounds() = default;

void Sounds::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    QSettings().setValue(EnabledKey, enabled);
    emit enabledChanged();
}

void Sounds::play(const QString &name)
{
#ifdef FINANS_HAVE_SOUND
    if (!m_available || !m_enabled)
        return;
    QSoundEffect *effect = m_effects.value(name);
    if (!effect) {
        qWarning("No sound named %s", qPrintable(name));
        return;
    }
    QElapsedTimer &started = m_started[name];
    if (started.isValid() && started.elapsed() < RepeatGapMs)
        return;
    started.start();
    effect->play();
#else
    Q_UNUSED(name)
#endif
}
