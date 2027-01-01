// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

// Holds the screen in landscape, either way round, while `landscape` is
// true; otherwise it turns as the device does. Only on Android: on a phone
// the game is played sideways (Main.qml). Elsewhere it does nothing.
class ScreenOrientation : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool landscape READ landscape WRITE setLandscape NOTIFY landscapeChanged)

public:
    explicit ScreenOrientation(QObject *parent = nullptr);

    bool landscape() const { return m_landscape; }
    void setLandscape(bool landscape);

signals:
    void landscapeChanged();

private:
    bool m_landscape = false;
};
