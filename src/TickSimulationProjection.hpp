#pragma once

#include "GDSimCore.hpp"
#include <Geode/Geode.hpp>
#include <vector>

namespace visualgaps::gdlevelgen {
class TickSimulationProjection {
public:
    bool build(
        Simulator const& simulator, double goalX, bool levelFullySupported,
        int maxTicks = 12000, int maxFrontier = 900,
        double timeLimit = 0.22, int maxSamples = 60000
    );
    void clear();
    std::vector<cocos2d::CCRect> const& safeRegions() const { return m_safeRegions; }
    std::vector<cocos2d::CCRect> const& lethalRegions() const { return m_lethalRegions; }
    int ticksSimulated() const { return m_ticksSimulated; }
    int frontierPeak() const { return m_frontierPeak; }
    bool completed() const { return m_completed; }
    bool hasSamples() const { return !m_safeRegions.empty() || !m_lethalRegions.empty(); }
private:
    std::vector<cocos2d::CCRect> m_safeRegions;
    std::vector<cocos2d::CCRect> m_lethalRegions;
    int m_ticksSimulated = 0;
    int m_frontierPeak = 0;
    bool m_completed = false;
};
} // namespace visualgaps::gdlevelgen
