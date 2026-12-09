// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ai/aistrategy.h"
#include "core/engine.h"

#include <QHash>
#include <QObject>

#include <memory>

namespace finans::ai {

// Drives AI-controlled players of an engine. Lives next to the engine on the
// server; acts after a short "thinking" delay so humans can follow along.
class AiDirector : public QObject
{
    Q_OBJECT

public:
    explicit AiDirector(GameEngine *engine, QObject *parent = nullptr);

    void control(PlayerId id, std::shared_ptr<AiStrategy> strategy);
    void release(PlayerId id);
    bool controls(PlayerId id) const { return m_strategies.contains(id); }
    void setThinkDelay(int ms) { m_delayMs = ms; }
    // Extra delay per square moved, so clients can finish animating first.
    void setStepDelay(int ms) { m_stepMs = ms; }

    // Re-evaluates whether an AI should act now.
    void poke();

private:
    void act();
    // The AI player that should act now, or NoPlayer.
    PlayerId nextActor() const;

    GameEngine *m_engine;
    QHash<PlayerId, std::shared_ptr<AiStrategy>> m_strategies;
    bool m_scheduled = false;
    int m_delayMs = 700;
    int m_stepMs = 250;
    int m_pendingSteps = 0;
};

} // namespace finans::ai
