// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QSize>
#include <QTimer>

class QQuickWindow;
class GameController;

// Records the app as a video (--record, a development aid): grabs the
// window that is showing, the game window or the start window, at a steady
// frame rate and pipes the frames to ffmpeg, which must be installed.
// Frames that come late are repeated, so the video keeps to real time.
// Each game event goes to <file>.events.jsonl with its time in the video, in
// seconds, to find the moments worth cutting out. Quits the app when done.
class Recorder : public QObject
{
    Q_OBJECT
public:
    Recorder(QQuickWindow *game, QQuickWindow *menu, GameController *controller, QObject *parent = nullptr);

    bool start(const QString &file, QSize size, int seconds, int fps, QString *error);

private:
    void frame();
    void finish();
    QQuickWindow *showing() const;

    QPointer<QQuickWindow> m_game;
    QPointer<QQuickWindow> m_menu;
    GameController *m_controller = nullptr;
    QProcess m_ffmpeg;
    QFile m_events;
    QTimer m_timer;
    QElapsedTimer m_clock;
    QSize m_size;
    int m_fps = 30;
    qint64 m_frames = 0;
    qint64 m_last = 0; // frames due when the recording ends
};
