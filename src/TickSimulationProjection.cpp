#include "TickSimulationProjection.hpp"
#include <cmath>
#include <map>
#include <set>
#include <tuple>

namespace visualgaps::gdlevelgen {
namespace {
constexpr double CELL = 4.0;
double hitboxSize(int mode, bool mini) {
    double size = mode == 4 ? 10.0 : mode == 6 ? 27.0 : 30.0;
    return size * (mini ? 0.6 : 1.0);
}
using RowKey = std::tuple<int, int, int>;
void mergeRows(std::map<RowKey, std::set<int>> const& rows, std::vector<cocos2d::CCRect>& output) {
    for (auto const& entry : rows) {
        int mode = std::get<0>(entry.first);
        bool mini = std::get<1>(entry.first) != 0;
        int gy = std::get<2>(entry.first);
        double size = hitboxSize(mode, mini);
        auto it = entry.second.begin();
        while (it != entry.second.end()) {
            int first = *it, last = first;
            ++it;
            while (it != entry.second.end() && *it == last + 1) { last = *it; ++it; }
            double centerY = (static_cast<double>(gy) + 0.5) * CELL;
            double left = static_cast<double>(first) * CELL + CELL * 0.5 - size * 0.5;
            double right = static_cast<double>(last) * CELL + CELL * 0.5 + size * 0.5;
            output.emplace_back(
                static_cast<float>(left), static_cast<float>(centerY - size * 0.5),
                static_cast<float>(right - left), static_cast<float>(size)
            );
        }
    }
}
}
void TickSimulationProjection::clear() {
    m_safeRegions.clear(); m_lethalRegions.clear();
    m_ticksSimulated = 0; m_frontierPeak = 0; m_completed = false;
}
bool TickSimulationProjection::build(
    Simulator const& simulator, double goalX, bool levelFullySupported,
    int maxTicks, int maxFrontier, double timeLimit, int maxSamples
) {
    clear();
    if (!levelFullySupported || goalX <= 0.0) return false;
    std::vector<ReachabilitySample> samples;
    if (!simulator.simulateReachability(
        goalX, maxTicks, maxFrontier, timeLimit, maxSamples,
        samples, m_ticksSimulated, m_frontierPeak, m_completed
    )) return false;

    std::map<RowKey, std::set<int>> safeRows, deadRows;
    std::set<std::pair<int, int>> safeCells;
    for (auto const& sample : samples) {
        int gx = static_cast<int>(std::floor(sample.x / CELL));
        int gy = static_cast<int>(std::floor(sample.y / CELL));
        if (sample.dead) deadRows[{sample.mode, sample.mini, gy}].insert(gx);
        else {
            safeRows[{sample.mode, sample.mini, gy}].insert(gx);
            safeCells.emplace(gx, gy);
        }
    }
    // Never paint a cell lethal if another valid branch reaches it alive.
    for (auto& row : deadRows) {
        int gy = std::get<2>(row.first);
        for (auto it = row.second.begin(); it != row.second.end();) {
            if (safeCells.count({*it, gy})) it = row.second.erase(it);
            else ++it;
        }
    }
    mergeRows(safeRows, m_safeRegions);
    mergeRows(deadRows, m_lethalRegions);
    return !samples.empty();
}
} // namespace visualgaps::gdlevelgen
