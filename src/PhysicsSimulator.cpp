#include "PhysicsSimulator.hpp"

#include <algorithm>
#include <utility>

PhysicsSimulator::PhysicsSimulator(
    std::vector<VGSimObjectRecord> const& objects,
    VGSimSettingsRecord const& settings
) {
    if (gd_abi_version() != 2)
        return;

    // gd_level_new uses pointer-range assignment; provide a valid dummy
    // pointer for an empty vector rather than null pointer arithmetic.
    VGSimObjectRecord emptyRecord{};
    auto const* data = objects.empty() ? &emptyRecord : objects.data();
    m_level = gd_level_new(
        data,
        static_cast<int>(objects.size()),
        &settings
    );
}

PhysicsSimulator::~PhysicsSimulator() {
    if (m_level)
        gd_level_free(m_level);
}

PhysicsSimulator::PhysicsSimulator(PhysicsSimulator&& other) noexcept
    : m_level(std::exchange(other.m_level, nullptr)) {}

PhysicsSimulator& PhysicsSimulator::operator=(PhysicsSimulator&& other) noexcept {
    if (this == &other)
        return *this;
    if (m_level)
        gd_level_free(m_level);
    m_level = std::exchange(other.m_level, nullptr);
    return *this;
}

bool PhysicsSimulator::isValid() const {
    return m_level && gd_abi_version() == 2;
}

PhysicsPathResult PhysicsSimulator::findPath(
    double goalX,
    int maxTicks,
    int inputPeriod,
    int maxFrontier,
    double timeLimitSeconds,
    bool useBucketPruning
) const {
    PhysicsPathResult result;
    if (!isValid() || maxTicks <= 0 || maxFrontier <= 0)
        return result;

    // A path can contain at most one input decision per simulated tick.
    result.inputs.resize(static_cast<std::size_t>(maxTicks));
    VGSimSearchOutput output{};

    int truncated = gd_find_path(
        m_level,
        goalX,
        maxTicks,
        std::max(1, inputPeriod),
        maxFrontier,
        std::max(0.0, timeLimitSeconds),
        useBucketPruning ? 1 : 0,
        &output,
        result.inputs.data(),
        static_cast<int>(result.inputs.size())
    );

    result.passed = output.passed != 0;
    result.maxX = output.max_x;
    result.ticks = output.ticks;
    result.frontierPeak = output.frontier_peak;
    result.inputs.resize(static_cast<std::size_t>(
        std::clamp(output.n_inputs, 0, maxTicks)
    ));

    char diagnostics[2048]{};
    gd_unsupported(m_level, diagnostics, sizeof(diagnostics));
    result.unsupported = diagnostics;

    // A truncated path should never be silently presented as complete.
    if (truncated != 0)
        result.passed = false;

    return result;
}
