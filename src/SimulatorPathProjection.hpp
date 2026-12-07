#pragma once

#include "GDSimCore.hpp"

#include <Geode/Geode.hpp>
#include <vector>

namespace visualgaps::gdlevelgen {

// A single simulator-validated control sequence. This is deliberately kept
// separate from the historical blue hitbox trail.
class SimulatorPathProjection {
public:
    bool build(
        Simulator const& simulator,
        double goalX,
        CCSize playerHitboxSize,
        bool levelFullySupported
    );
    void clear();
    std::vector<CCRect> const& samples() const { return m_samples; }
    bool passed() const { return m_passed; }

private:
    std::vector<CCRect> m_samples;
    bool m_passed = false;
};

} // namespace visualgaps::gdlevelgen
