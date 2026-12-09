// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "net/framing.h"

#include <QObject>
#include <QTcpSocket>

namespace finans::net {

// A framed JSON message channel on top of a TCP socket. Takes ownership of the socket.
class Connection : public QObject
{
    Q_OBJECT

public:
    explicit Connection(QTcpSocket *socket, QObject *parent = nullptr);

    void send(const QJsonObject &message);
    void close();
    QTcpSocket *socket() const { return m_socket; }
    QString peerDescription() const;

signals:
    void messageReceived(const QJsonObject &message);
    void disconnected();
    void protocolError(const QString &error);

private:
    void onReadyRead();

    QTcpSocket *m_socket;
    FrameDecoder m_decoder;
};

} // namespace finans::net
