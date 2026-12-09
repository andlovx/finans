// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/network.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>

#include <cmath>

namespace finans::ai {

namespace {
float sigmoid(float z)
{
    return 1.0f / (1.0f + std::exp(-z));
}

// Five decimals are plenty for a weight and keep the file small.
double rounded(float x)
{
    return std::round(static_cast<double>(x) * 1e5) / 1e5;
}

QJsonArray toArray(const std::vector<float> &v)
{
    QJsonArray a;
    for (float x : v)
        a.append(rounded(x));
    return a;
}

bool fromArray(const QJsonValue &value, std::size_t size, std::vector<float> &out)
{
    const QJsonArray a = value.toArray();
    if (static_cast<std::size_t>(a.size()) != size)
        return false;
    out.resize(size);
    for (std::size_t i = 0; i < size; ++i)
        out[i] = static_cast<float>(a.at(static_cast<qsizetype>(i)).toDouble());
    return true;
}
} // namespace

ValueNetwork::ValueNetwork(int inputs, int hidden, quint32 seed)
    : m_inputs(inputs)
    , m_hidden(hidden)
    , m_w1(static_cast<std::size_t>(inputs) * static_cast<std::size_t>(hidden))
    , m_b1(static_cast<std::size_t>(hidden), 0.0f)
    , m_w2(static_cast<std::size_t>(hidden))
{
    QRandomGenerator rng(seed);
    const auto uniform = [&rng](float limit) { return static_cast<float>((rng.generateDouble() * 2 - 1) * limit); };
    const float l1 = 1.0f / std::sqrt(static_cast<float>(inputs));
    for (float &w : m_w1)
        w = uniform(l1);
    const float l2 = 1.0f / std::sqrt(static_cast<float>(hidden));
    for (float &w : m_w2)
        w = uniform(l2);
}

float ValueNetwork::forward(const std::vector<float> &x, std::vector<float> &h, std::vector<int> &nonzero) const
{
    nonzero.clear();
    for (int i = 0; i < m_inputs; ++i) {
        if (x[static_cast<std::size_t>(i)] != 0.0f)
            nonzero.push_back(i);
    }
    h.assign(static_cast<std::size_t>(m_hidden), 0.0f);
    float z = m_b2;
    for (int j = 0; j < m_hidden; ++j) {
        const float *w = m_w1.data() + static_cast<std::size_t>(j) * static_cast<std::size_t>(m_inputs);
        float a = m_b1[static_cast<std::size_t>(j)];
        for (int i : nonzero)
            a += w[i] * x[static_cast<std::size_t>(i)];
        const float t = std::tanh(a);
        h[static_cast<std::size_t>(j)] = t;
        z += m_w2[static_cast<std::size_t>(j)] * t;
    }
    return sigmoid(z);
}

float ValueNetwork::evaluate(const std::vector<float> &x) const
{
    if (!isValid() || static_cast<int>(x.size()) != m_inputs)
        return 0.5f;
    thread_local std::vector<float> h;
    thread_local std::vector<int> nonzero;
    return forward(x, h, nonzero);
}

float ValueNetwork::train(const std::vector<float> &x, float target, float learningRate)
{
    if (!isValid() || static_cast<int>(x.size()) != m_inputs)
        return 0.5f;
    thread_local std::vector<float> h;
    thread_local std::vector<int> nonzero;
    const float y = forward(x, h, nonzero);
    // Cross-entropy with a sigmoid output: the gradient at the output is y - target.
    const float dz = y - target;
    for (int j = 0; j < m_hidden; ++j) {
        const std::size_t sj = static_cast<std::size_t>(j);
        const float dh = dz * m_w2[sj] * (1.0f - h[sj] * h[sj]);
        m_w2[sj] -= learningRate * dz * h[sj];
        float *w = m_w1.data() + sj * static_cast<std::size_t>(m_inputs);
        for (int i : nonzero)
            w[i] -= learningRate * dh * x[static_cast<std::size_t>(i)];
        m_b1[sj] -= learningRate * dh;
    }
    m_b2 -= learningRate * dz;
    return y;
}

QJsonObject ValueNetwork::toJson() const
{
    return {{QStringLiteral("format"), 1},
            {QStringLiteral("inputs"), m_inputs},
            {QStringLiteral("hidden"), m_hidden},
            {QStringLiteral("w1"), toArray(m_w1)},
            {QStringLiteral("b1"), toArray(m_b1)},
            {QStringLiteral("w2"), toArray(m_w2)},
            {QStringLiteral("b2"), rounded(m_b2)}};
}

std::optional<ValueNetwork> ValueNetwork::fromJson(const QJsonObject &o, QString *error)
{
    ValueNetwork n;
    n.m_inputs = o.value(QStringLiteral("inputs")).toInt();
    n.m_hidden = o.value(QStringLiteral("hidden")).toInt();
    const auto inputs = static_cast<std::size_t>(n.m_inputs);
    const auto hidden = static_cast<std::size_t>(n.m_hidden);
    if (o.value(QStringLiteral("format")).toInt() != 1 || n.m_inputs <= 0 || n.m_hidden <= 0
        || !fromArray(o.value(QStringLiteral("w1")), inputs * hidden, n.m_w1)
        || !fromArray(o.value(QStringLiteral("b1")), hidden, n.m_b1)
        || !fromArray(o.value(QStringLiteral("w2")), hidden, n.m_w2)) {
        if (error)
            *error = QStringLiteral("not a value network in format 1");
        return std::nullopt;
    }
    n.m_b2 = static_cast<float>(o.value(QStringLiteral("b2")).toDouble());
    return n;
}

bool ValueNetwork::save(const QString &path, const QJsonObject &info, QString *error) const
{
    QJsonObject o = toJson();
    if (!info.isEmpty())
        o.insert(QStringLiteral("info"), info);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
    return true;
}

std::optional<ValueNetwork> ValueNetwork::load(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("%1: %2").arg(path, f.errorString());
        return std::nullopt;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &parseError);
    if (doc.isNull()) {
        if (error)
            *error = QStringLiteral("%1: %2").arg(path, parseError.errorString());
        return std::nullopt;
    }
    return fromJson(doc.object(), error);
}

} // namespace finans::ai
