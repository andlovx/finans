// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "net/discovery.h"

#include "core/protocol.h"

#include <QJsonDocument>
#include <QNetworkDatagram>
#include <QNetworkInterface>

namespace finans::net {

DiscoveryResponder::DiscoveryResponder(InfoProvider info, QObject *parent)
    : QObject(parent)
    , m_info(std::move(info))
{
    connect(&m_socket, &QUdpSocket::readyRead, this, &DiscoveryResponder::onReadyRead);
}

bool DiscoveryResponder::start(quint16 port)
{
    return m_socket.bind(QHostAddress::AnyIPv4, port,
                         QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
}

void DiscoveryResponder::onReadyRead()
{
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_socket.receiveDatagram();
        if (dg.data() != protocol::DiscoveryQuery)
            continue;
        const QByteArray reply = QJsonDocument(m_info()).toJson(QJsonDocument::Compact);
        m_socket.writeDatagram(reply, dg.senderAddress(), static_cast<quint16>(dg.senderPort()));
    }
}

DiscoveryBrowser::DiscoveryBrowser(QObject *parent)
    : QObject(parent)
{
    connect(&m_socket, &QUdpSocket::readyRead, this, &DiscoveryBrowser::onReadyRead);
}

void DiscoveryBrowser::probe(quint16 port)
{
    if (!m_bound)
        m_bound = m_socket.bind(QHostAddress::AnyIPv4, 0);

    m_socket.writeDatagram(protocol::DiscoveryQuery, QHostAddress::Broadcast, port);
    // Some systems only deliver directed broadcasts, so also probe each interface.
    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        if (!(iface.flags() & QNetworkInterface::IsUp) || !(iface.flags() & QNetworkInterface::CanBroadcast))
            continue;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (!entry.broadcast().isNull())
                m_socket.writeDatagram(protocol::DiscoveryQuery, entry.broadcast(), port);
        }
    }
    // Servers running on this machine.
    m_socket.writeDatagram(protocol::DiscoveryQuery, QHostAddress::LocalHost, port);
}

void DiscoveryBrowser::onReadyRead()
{
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_socket.receiveDatagram();
        const QJsonDocument doc = QJsonDocument::fromJson(dg.data());
        if (!doc.isObject())
            continue;
        QJsonObject info = doc.object();
        QHostAddress addr = dg.senderAddress();
        if (addr.protocol() == QAbstractSocket::IPv6Protocol) {
            bool ok = false;
            const QHostAddress v4(addr.toIPv4Address(&ok));
            if (ok)
                addr = v4;
        }
        info.insert(QStringLiteral("host"), addr.toString());
        emit serverFound(info);
    }
}

} // namespace finans::net
