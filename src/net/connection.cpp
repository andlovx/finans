// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "net/connection.h"

namespace finans::net {

Connection::Connection(QTcpSocket *socket, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
{
    m_socket->setParent(this);
    m_socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    connect(m_socket, &QTcpSocket::readyRead, this, &Connection::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &Connection::disconnected);
}

void Connection::send(const QJsonObject &message)
{
    if (m_socket->state() == QAbstractSocket::ConnectedState)
        m_socket->write(encodeFrame(message));
}

void Connection::close()
{
    m_socket->disconnectFromHost();
}

QString Connection::peerDescription() const
{
    return QStringLiteral("%1:%2").arg(m_socket->peerAddress().toString()).arg(m_socket->peerPort());
}

void Connection::onReadyRead()
{
    m_decoder.feed(m_socket->readAll());
    for (;;) {
        QJsonObject msg;
        QString error;
        switch (m_decoder.next(&msg, &error)) {
        case FrameDecoder::Status::NeedMore:
            return;
        case FrameDecoder::Status::Ok:
            emit messageReceived(msg);
            break;
        case FrameDecoder::Status::Error:
            m_decoder.clear();
            emit protocolError(error);
            m_socket->abort();
            return;
        }
    }
}

} // namespace finans::net
