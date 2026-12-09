// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QJsonObject>
#include <QString>

#include <optional>
#include <vector>

namespace finans::ai {

// A small neural network that estimates how likely a player is to win from
// a position (see FeatureEncoder): one hidden layer of tanh units, a sigmoid
// output. Trained by finans-train; read-only while playing, so one network
// can serve several computer players and threads at once.
class ValueNetwork
{
public:
    ValueNetwork() = default;
    // Small random weights.
    ValueNetwork(int inputs, int hidden, quint32 seed);

    bool isValid() const { return m_inputs > 0 && m_hidden > 0; }
    int inputs() const { return m_inputs; }
    int hidden() const { return m_hidden; }

    // The chance (0-1) that the player the features were encoded for wins.
    float evaluate(const std::vector<float> &x) const;
    // One gradient step towards `target` (0-1), on the cross-entropy loss.
    // Returns the value before the step.
    float train(const std::vector<float> &x, float target, float learningRate);

    QJsonObject toJson() const;
    static std::optional<ValueNetwork> fromJson(const QJsonObject &o, QString *error = nullptr);
    bool save(const QString &path, const QJsonObject &info = {}, QString *error = nullptr) const;
    static std::optional<ValueNetwork> load(const QString &path, QString *error = nullptr);

private:
    // Hidden activations for x; the indices of the non-zero inputs (most are zero).
    float forward(const std::vector<float> &x, std::vector<float> &h, std::vector<int> &nonzero) const;

    int m_inputs = 0;
    int m_hidden = 0;
    std::vector<float> m_w1; // hidden x inputs, row per hidden unit
    std::vector<float> m_b1;
    std::vector<float> m_w2; // hidden
    float m_b2 = 0;
};

} // namespace finans::ai
