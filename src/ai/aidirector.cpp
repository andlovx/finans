// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ai/aidirector.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

namespace finans::ai {

AiDirector::AiDirector(GameEngine *engine, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
{
    connect(m_engine, &GameEngine::stateChanged, this, &AiDirector::poke);
    connect(m_engine, &GameEngine::eventOccurred, this, [this](const QJsonObject &ev) {
        if (ev.value(QStringLiteral("type")).toString() == QLatin1StringView("moved"))
            m_pendingSteps += static_cast<int>(ev.value(QStringLiteral("path")).toArray().size());
    });
}

void AiDirector::control(PlayerId id, std::shared_ptr<AiStrategy> strategy)
{
    m_strategies.insert(id, std::move(strategy));
    poke();
}

void AiDirector::release(PlayerId id)
{
    m_strategies.remove(id);
    // A command decided for them and waiting for step() is no longer theirs.
    if (m_held && m_held->player == id)
        m_held.reset();
}

PlayerId AiDirector::nextActor() const
{
    const GameState &s = m_engine->state();
    if (s.phase == Phase::Lobby || s.phase == Phase::GameOver)
        return NoPlayer;
    // A person settling a debt: everyone waits.
    if (!s.debts.isEmpty())
        return NoPlayer;
    // In the bond auction every player bids, not only the current one.
    if (s.phase == Phase::AwaitBids) {
        for (PlayerId id : s.auctionBidders) {
            if (m_strategies.contains(id))
                return id;
        }
        return NoPlayer;
    }
    // A choice may belong to another player (the owner selling a ticket).
    if (s.phase == Phase::AwaitChoice) {
        const PlayerId id = s.choices.isEmpty() ? NoPlayer : s.choices.first().player;
        return m_strategies.contains(id) ? id : NoPlayer;
    }
    return m_strategies.contains(s.currentPlayerId()) ? s.currentPlayerId() : NoPlayer;
}

void AiDirector::setWaiting(bool on)
{
    if (m_waiting == on)
        return;
    m_waiting = on;
    if (!on) {
        // The screens have shown the walks: no extra time for them.
        m_pendingSteps = 0;
        poke();
    }
}

void AiDirector::poke()
{
    if (m_waiting || m_scheduled || m_held || nextActor() == NoPlayer)
        return;
    m_scheduled = true;
    const int delay = m_delayMs + m_pendingSteps * m_stepMs;
    m_pendingSteps = 0;
    QTimer::singleShot(delay, this, &AiDirector::act);
}

void AiDirector::act()
{
    m_scheduled = false;
    // A screen began to show something meanwhile: on when it is done.
    if (m_waiting)
        return;
    const PlayerId id = nextActor();
    auto it = m_strategies.constFind(id);
    if (it == m_strategies.constEnd())
        return;
    const std::optional<Command> cmd = (*it)->decide(*m_engine, id);
    if (!cmd)
        return;
    if (m_stepping) {
        m_held = cmd;
        emit stepReady(cmd->toJson());
        return;
    }
    const GameEngine::Result r = m_engine->apply(*cmd);
    if (!r.ok)
        qWarning("AI %d command rejected: %s", id, qPrintable(r.error));
}

void AiDirector::step()
{
    if (!m_held)
        return;
    const Command cmd = *m_held;
    m_held.reset();
    const GameEngine::Result r = m_engine->apply(cmd);
    if (!r.ok) {
        // Something else changed the game meanwhile (a person at the table):
        // decide again.
        qWarning("AI %d command rejected: %s", cmd.player, qPrintable(r.error));
        poke();
    }
}

} // namespace finans::ai
