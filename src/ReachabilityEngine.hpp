#pragma once

#include "PhysicsState.hpp"
#include "CollisionScanner.hpp"

#include <vector>

struct ReachableSample {
    CCRect hitbox;
    unsigned int step = 0;
};

class ReachabilityEngine {
public:
    // Short-horizon, branching kinematic estimate. This is not a replacement
    // for Geometry Dash's internal collision/physics simulation.
    void project(
        VisualGapsPlayerState const& player,
        CCRect const& playerHitbox,
        CollisionScanner const& scanner,
        float dt,
        unsigned int steps
    );

    void clear();
    std::vector<ReachableSample> const& getSamples() const;

private:
    std::vector<ReachableSample> m_samples;
};
