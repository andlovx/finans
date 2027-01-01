// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QJsonObject>
#include <QObject>
#include <QUdpSocket>

#include <functional>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

namespace finans::net {

// Server side: answers UDP broadcast probes on the LAN with a JSON description.
class DiscoveryResponder : public QObject
{
    Q_OBJECT

public:
    using InfoProvider = std::function<QJsonObject()>;
    explicit DiscoveryResponder(InfoProvider info, QObject *parent = nullptr);
    ~DiscoveryResponder() override;
    bool start(quint16 port);

private:
    void onReadyRead();
    InfoProvider m_info;
    QUdpSocket m_socket;
#ifdef Q_OS_ANDROID
    // Android drops broadcasts from the Wi-Fi unless an app holds a
    // multicast lock: held while this answers.
    QJniObject m_multicastLock;
#endif
};

// Client side: broadcasts a probe and reports answering servers.
class DiscoveryBrowser : public QObject
{
    Q_OBJECT

public:
    explicit DiscoveryBrowser(QObject *parent = nullptr);
    void probe(quint16 port);

signals:
    // info contains at least {host, port, name, players, started}
    void serverFound(const QJsonObject &info);

private:
    void onReadyRead();
    QUdpSocket m_socket;
    bool m_bound = false;
};

} // namespace finans::net
