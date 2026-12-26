// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "sounds.h"

#include <QGuiApplication>
#include <QMetaObject>
#include <QSettings>
#include <QUrl>

#include <atomic>

#ifdef FINANS_HAVE_SOUND
#include <QSoundEffect>
#endif

namespace {
const QString EnabledKey = QStringLiteral("sound/enabled");
constexpr qint64 RepeatGapMs = 120;
// The one Sounds (a QML singleton), for the message handler, and the
// handler it replaced.
std::atomic<Sounds *> instance = nullptr;
QtMessageHandler previousHandler = nullptr;
std::atomic<bool> notifierFlood = false;

bool fromSound(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (type != QtWarningMsg && type != QtCriticalMsg)
        return false;
    const QLatin1StringView category(context.category ? context.category : "");
    return category.startsWith(QLatin1StringView("qt.multimedia"))
           || message.startsWith(QLatin1StringView("QSocketNotifier: Invalid socket"));
}
} // namespace

// Runs on whichever thread logs: the sounds are turned off on their own.
void Sounds::watchMessages(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const bool flood = message.startsWith(QLatin1StringView("QSocketNotifier: Invalid socket"));
    // Once is enough to tell: the rest of a flood is left out.
    if (!(flood && notifierFlood.exchange(true)) && previousHandler)
        previousHandler(type, context, message);
    if (!fromSound(type, context, message))
        return;
    if (Sounds *sounds = instance.load()) {
        const QString why = message;
        QMetaObject::invokeMethod(sounds, [sounds, why] { sounds->turnOff(why); }, Qt::QueuedConnection);
    }
}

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
        const QString key = QString::fromLatin1(name);
        connect(effect, &QSoundEffect::statusChanged, this, [this, effect, key] {
            if (effect->status() == QSoundEffect::Error)
                turnOff(QStringLiteral("the sound \"%1\" could not be loaded or played").arg(key));
        });
        m_effects.insert(key, effect);
    }
    instance = this;
    previousHandler = qInstallMessageHandler(&Sounds::watchMessages);
#endif
}

Sounds::~Sounds()
{
    if (instance.load() == this) {
        instance = nullptr;
        qInstallMessageHandler(previousHandler);
    }
}

void Sounds::turnOff(const QString &why)
{
    if (!m_available)
        return;
    m_available = false;
#ifdef FINANS_HAVE_SOUND
    for (QSoundEffect *effect : std::as_const(m_effects)) {
        effect->stop();
        effect->deleteLater();
    }
#endif
    m_effects.clear();
    qWarning("Sounds are off for the rest of this run: %s", qPrintable(why));
    emit availableChanged();
}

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
