// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QJsonObject>

namespace finans::net {

// Frames are a 4-byte big-endian length followed by a compact UTF-8 JSON object.
QByteArray encodeFrame(const QJsonObject &message);

class FrameDecoder
{
public:
    enum class Status { NeedMore, Ok, Error };
    static constexpr quint32 MaxFrameSize = 4 * 1024 * 1024;

    void feed(const QByteArray &data) { m_buffer.append(data); }
    Status next(QJsonObject *out, QString *error = nullptr);
    void clear() { m_buffer.clear(); }

private:
    QByteArray m_buffer;
};

} // namespace finans::net
