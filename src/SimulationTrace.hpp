#pragma once

#include "PhysicsState.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

// Independent per-leg trace capture. This records the real game state produced
// by Geometry Dash; it does not approximate physics or predict a future route.
enum class SimulationLegOutcome {
    Pending,
    Dead,
    Survived,
    Recovered,
    Diverged,
    Unverified
};

struct SimulationTracePoint {
    uint64_t tick = 0;
    VisualGapsPlayerState player;
    CCRect hitbox = CCRectZero;
};

struct SimulationTraceLeg {
    // Link every captured replay path back to the exact macro input and
    // timing offset that produced it.
    size_t inputIndex = static_cast<size_t>(-1);
    int timingOffset = 0;
    uint64_t baselineTick = 0;
    uint64_t clickTick = 0;
    CCPoint clickPosition = CCPointZero;
    SimulationLegOutcome outcome = SimulationLegOutcome::Pending;
    std::vector<SimulationTracePoint> points;
};

class SimulationTrace {
public:
    static constexpr size_t MAX_POINTS_PER_LEG = 12000;
    static constexpr size_t MAX_LEGS = 512;

    void clear() {
        m_legs.clear();
        m_active = false;
    }

    void beginLeg(
        uint64_t tick, CCPoint position, size_t inputIndex,
        uint64_t baselineTick, int timingOffset
    ) {
        if (m_active)
            finishLeg(SimulationLegOutcome::Unverified);

        if (m_legs.size() >= MAX_LEGS)
            m_legs.erase(m_legs.begin());

        SimulationTraceLeg leg;
        leg.inputIndex = inputIndex;
        leg.baselineTick = baselineTick;
        leg.timingOffset = timingOffset;
        leg.clickTick = tick;
        leg.clickPosition = position;
        m_legs.push_back(std::move(leg));
        m_active = true;
    }

    void capture(uint64_t tick, PlayerObject* player) {
        if (!m_active || !player)
            return;

        auto& leg = m_legs.back();
        if (leg.points.size() >= MAX_POINTS_PER_LEG)
            return;

        SimulationTracePoint point;
        point.tick = tick;
        point.player = VisualGapsPlayerState::capture(player);
        point.hitbox = player->getObjectRect();
        leg.points.push_back(std::move(point));
    }

    void finishLeg(SimulationLegOutcome outcome) {
        if (!m_active || m_legs.empty())
            return;
        m_legs.back().outcome = outcome;
        m_active = false;
    }

    bool isCapturing() const { return m_active; }
    std::vector<SimulationTraceLeg> const& getLegs() const { return m_legs; }

private:
    std::vector<SimulationTraceLeg> m_legs;
    bool m_active = false;
};
