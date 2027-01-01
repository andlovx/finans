// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "screenorientation.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

ScreenOrientation::ScreenOrientation(QObject *parent)
    : QObject(parent)
{
}

void ScreenOrientation::setLandscape(bool landscape)
{
    if (m_landscape == landscape)
        return;
    m_landscape = landscape;
    emit landscapeChanged();
#ifdef Q_OS_ANDROID
    // ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE, or
    // SCREEN_ORIENTATION_UNSPECIFIED to turn freely again; asked of the
    // activity on Android's main thread.
    const jint orientation = landscape ? 6 : -1;
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([orientation] {
        const QJniObject activity = QNativeInterface::QAndroidApplication::context();
        activity.callMethod<void>("setRequestedOrientation", "(I)V", orientation);
    });
#endif
}
