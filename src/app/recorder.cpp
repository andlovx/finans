// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "recorder.h"
#include "gamecontroller.h"

#include <QCoreApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QQuickWindow>

Recorder::Recorder(QQuickWindow *game, QQuickWindow *menu, GameController *controller, QObject *parent)
    : QObject(parent)
    , m_game(game)
    , m_menu(menu)
    , m_controller(controller)
{
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Recorder::frame);
}

bool Recorder::start(const QString &file, QSize size, int seconds, int fps, QString *error)
{
    m_size = size;
    m_fps = fps;
    m_last = static_cast<qint64>(seconds) * fps;
    m_events.setFileName(file + QStringLiteral(".events.jsonl"));
    if (!m_events.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        *error = m_events.errorString();
        return false;
    }
    connect(m_controller, &GameController::gameEvent, this, [this](const QVariantMap &event) {
        QJsonObject line = QJsonObject::fromVariantMap(event);
        line.insert(QStringLiteral("t"), static_cast<double>(m_clock.elapsed()) / 1000.0);
        m_events.write(QJsonDocument(line).toJson(QJsonDocument::Compact) + '\n');
        m_events.flush();
    });

    // Raw frames in, H.264 out.
    m_ffmpeg.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    m_ffmpeg.start(QStringLiteral("ffmpeg"),
                   {QStringLiteral("-y"), QStringLiteral("-loglevel"), QStringLiteral("error"),
                    QStringLiteral("-f"), QStringLiteral("rawvideo"), QStringLiteral("-pix_fmt"), QStringLiteral("bgra"),
                    QStringLiteral("-s"), QStringLiteral("%1x%2").arg(size.width()).arg(size.height()),
                    QStringLiteral("-r"), QString::number(fps), QStringLiteral("-i"), QStringLiteral("-"),
                    QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-preset"), QStringLiteral("veryfast"),
                    QStringLiteral("-crf"), QStringLiteral("16"), QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"), file});
    if (!m_ffmpeg.waitForStarted()) {
        *error = QStringLiteral("cannot run ffmpeg: %1").arg(m_ffmpeg.errorString());
        return false;
    }
    m_clock.start();
    m_timer.start(1000 / fps);
    return true;
}

QQuickWindow *Recorder::showing() const
{
    if (m_game && m_game->isVisible())
        return m_game;
    return m_menu && m_menu->isVisible() ? m_menu.data() : m_game.data();
}

void Recorder::frame()
{
    QQuickWindow *window = showing();
    // Not before it is on screen: an offscreen grab rebuilds the scene and
    // crashes in Qt's curve renderer (Qt 6.7).
    if (!window || !window->isExposed())
        return;
    QImage image = window->grabWindow();
    if (image.size() != m_size)
        image = image.scaled(m_size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (image.size() != m_size) { // the start window: in the middle of a dark frame
        QImage framed(m_size, QImage::Format_RGB32);
        framed.fill(QColor(0x1b, 0x21, 0x2b));
        QPainter painter(&framed);
        painter.drawImage((m_size.width() - image.width()) / 2, (m_size.height() - image.height()) / 2, image);
        painter.end();
        image = framed;
    }
    image = image.convertToFormat(QImage::Format_RGB32);
    // As many frames as real time asks for: a late frame is repeated.
    const qint64 due = qMin(m_last, m_clock.elapsed() * m_fps / 1000 + 1);
    for (; m_frames < due; ++m_frames)
        m_ffmpeg.write(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes());
    // Keep up with ffmpeg rather than pile frames up in memory.
    while (m_ffmpeg.bytesToWrite() > 0 && m_ffmpeg.waitForBytesWritten(1000)) {
    }
    if (m_frames >= m_last)
        finish();
}

void Recorder::finish()
{
    m_timer.stop();
    m_ffmpeg.closeWriteChannel();
    m_ffmpeg.waitForFinished(120000);
    m_events.close();
    // exit(), not quit(): quit() asks the window to close, and during a game
    // the window asks the player first.
    QCoreApplication::exit(m_ffmpeg.exitCode() == 0 ? 0 : 1);
}
