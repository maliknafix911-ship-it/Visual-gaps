#include "SimulatorPathProjection.hpp"

#include <algorithm>
#include <cmath>

namespace visualgaps::gdlevelgen {

void SimulatorPathProjection::clear() {
    m_samples.clear();
    m_passed = false;
}

bool SimulatorPathProjection::build(
    Simulator const& simulator,
    double goalX,
    cocos2d::CCSize playerHitboxSize,
    bool levelFullySupported
) {
    clear();

    // Never color an approximate route green when the level contains
    // mechanics the imported simulator cannot model.
    if (!levelFullySupported || goalX <= 0.0 ||
        playerHitboxSize.width <= 0.f || playerHitboxSize.height <= 0.f)
        return false;

    SearchOutput result{};
    std::vector<uint8_t> inputs;

    // Bounded search keeps the reset-time cost predictable on mobile.
    // A found path is still a real step-by-step simulation, not a velocity
    // extrapolation. If the budget expires, no green region is emitted.
    constexpr int MAX_TICKS = 24000;
    constexpr int MAX_FRONTIER = 1800;
    constexpr double TIME_BUDGET_SECONDS = 0.12;
    if (!simulator.findPath(
        goalX, MAX_TICKS, 1, MAX_FRONTIER,
        TIME_BUDGET_SECONDS, true, result, inputs
    ) || !result.passed || inputs.empty())
        return false;

    void* state = simulator.initialState();
    if (!state)
        return false;

    const float halfW = playerHitboxSize.width * 0.5f;
    const float halfH = playerHitboxSize.height * 0.5f;
    m_samples.reserve(inputs.size());

    for (uint8_t input : inputs) {
        void* next = simulator.step(state, input != 0);
        simulator.freeState(state);
        state = next;
        if (!state) {
            clear();
            return false;
        }

        StateView view{};
        if (!simulator.readState(state, view) || view.dead) {
            simulator.freeState(state);
            clear();
            return false;
        }

        m_samples.emplace_back(
            static_cast<float>(view.x) - halfW,
            static_cast<float>(view.y) - halfH,
            halfW * 2.f,
            halfH * 2.f
        );
    }

    simulator.freeState(state);
    m_passed = !m_samples.empty();
    return m_passed;
}

} // namespace visualgaps::gdlevelgen
