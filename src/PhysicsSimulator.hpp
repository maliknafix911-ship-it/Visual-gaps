#pragma once

#include "third_party/gdlevelgen/gdsim.h"

#include <cstdint>
#include <string>
#include <vector>

struct PhysicsPathResult {
    bool passed = false;
    double maxX = 0.0;
    int ticks = 0;
    int frontierPeak = 0;
    std::vector<uint8_t> inputs;
    std::string unsupported;
};

// RAII wrapper around the vendored GD 2.2081 physics/search engine.
// The caller supplies records converted from the live level. This class owns
// the native simulator level and keeps the upstream C ABI out of game hooks.
class PhysicsSimulator {
public:
    PhysicsSimulator(
        std::vector<VGSimObjectRecord> const& objects,
        VGSimSettingsRecord const& settings
    );
    ~PhysicsSimulator();

    PhysicsSimulator(PhysicsSimulator const&) = delete;
    PhysicsSimulator& operator=(PhysicsSimulator const&) = delete;

    PhysicsSimulator(PhysicsSimulator&& other) noexcept;
    PhysicsSimulator& operator=(PhysicsSimulator&& other) noexcept;

    bool isValid() const;
    PhysicsPathResult findPath(
        double goalX,
        int maxTicks,
        int inputPeriod = 1,
        int maxFrontier = 512,
        double timeLimitSeconds = 0.15,
        bool useBucketPruning = true
    ) const;

private:
    void* m_level = nullptr;
};
