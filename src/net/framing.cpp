// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "net/framing.h"

#include <QJsonDocument>
#include <QtEndian>

namespace finans::net {

QByteArray encodeFrame(const QJsonObject &message)
{
    const QByteArray payload = QJsonDocument(message).toJson(QJsonDocument::Compact);
    QByteArray frame(4, Qt::Uninitialized);
    qToBigEndian<quint32>(static_cast<quint32>(payload.size()), frame.data());
    frame.append(payload);
    return frame;
}

FrameDecoder::Status FrameDecoder::next(QJsonObject *out, QString *error)
{
    if (m_buffer.size() < 4)
        return Status::NeedMore;
    const quint32 len = qFromBigEndian<quint32>(m_buffer.constData());
    if (len > MaxFrameSize) {
        if (error)
            *error = QStringLiteral("frame too large (%1 bytes)").arg(len);
        return Status::Error;
    }
    if (m_buffer.size() < static_cast<qsizetype>(4 + len))
        return Status::NeedMore;
    const QByteArray payload = m_buffer.mid(4, len);
    m_buffer.remove(0, 4 + len);

    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("invalid JSON frame: %1").arg(pe.errorString());
        return Status::Error;
    }
    *out = doc.object();
    return Status::Ok;
}

} // namespace finans::net
