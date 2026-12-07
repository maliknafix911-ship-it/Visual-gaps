#pragma once

#include <cstdint>
#include <vector>

namespace visualgaps::gdlevelgen {

#pragma pack(push, 8)
struct ObjectRecord {
    int32_t index, category, type, gamemode;
    int32_t flipX, flipY, flipped, multiActivate, passable, freeMode, indexed, hasObb;
    int32_t t354, t345, t347, t351, t352, t353, t443, targetGroupValid;
    int32_t slopeDirection, reserved;
    double x, y, x0, y0, x1, y1, radius, rotation, speed;
    double obb[8];
    double t51, t54, t346, t348, t349, t350, targetX, targetY, slopeTheta;
};
struct SettingsRecord {
    int32_t startMode, startMini, startUpsideDown, fixGravityBug, fixRadiusCollision, reserved;
    double startSpeed, spawnY, maxGameplayY, length;
};
struct TriggerRecord {
    int32_t kind, target, spawnTriggered, easing, lockX, enable;
    double x, dx, dy, duration, rate, modX, delay;
};
struct SetRecord {
    int32_t always, reserved;
    double minX, maxX;
};
struct StateView {
    double x, y, previousX, previousY, yVelocity, speed, robotBoost, gravityMod, spiderTeleportTime, dashSlope, time;
    double lastFlipTime, lastModeChangeTime, corridorMin, corridorMax, previousCorridorMax, pendingSpeed;
    double slopeYVelocity, slopeAngle, slopeVelocity, slopeEnterTime;
    int64_t tick;
    int32_t mode, mini, upsideDown, held, buffer, ringHeldSnapshot, ringBufferSnapshot, usedNormalRing;
    int32_t onGround, grounded, rising, outsideClamp, jumpReleased, spiderPending, dashing, teleported;
    int32_t fixGravityBug, dead, killer, outOfBoundsPrevious, hasCorridor, freeMode, hasPendingSpeed;
    int32_t previousTopUid, previousBottomUid, onSlope, wasOnSlope, slopeCeiling, slopeUid, slopeDescending, slopeClamped;
    int32_t touchedCount, activatedCount, speedLogCount;
    int32_t touched[32];
    int32_t activated[128];
    double speedLog[3 * 64];
};
struct ReachabilitySample {
    double x = 0.0, y = 0.0;
    int64_t tick = 0;
    int32_t mode = 0, mini = 0, dead = 0;
};
struct SearchOutput {
    int32_t passed, ticks, frontierPeak, inputCount;
    double maxX;
};
#pragma pack(pop)

// Thin, ABI-checked wrapper around the MIT-licensed gd-levelgen C++ core.
// The caller is responsible for converting the active GD level into these records.
class Simulator {
public:
    Simulator() = default;
    ~Simulator();
    Simulator(Simulator const&) = delete;
    Simulator& operator=(Simulator const&) = delete;
    Simulator(Simulator&& other) noexcept;
    Simulator& operator=(Simulator&& other) noexcept;

    static bool isAvailable();
    bool create(
        std::vector<ObjectRecord> const& objects,
        SettingsRecord const& settings
    );
    void setTriggerEngine(
        std::vector<TriggerRecord> const& triggers,
        std::vector<int32_t> const& triggerGroups,
        std::vector<int32_t> const& triggerOffsets,
        std::vector<SetRecord> const& sets,
        std::vector<int32_t> const& setGroups,
        std::vector<int32_t> const& setGroupOffsets,
        std::vector<int32_t> const& setObjects,
        std::vector<int32_t> const& setObjectOffsets
    );
    void* initialState() const;
    void* step(void* state, bool held) const;
    bool readState(void* state, StateView& output) const;
    bool simulateReachability(
        double goalX, int maxTicks, int maxFrontier, double timeLimit,
        int maxSamples, std::vector<ReachabilitySample>& samples,
        int& ticksSimulated, int& frontierPeak, bool& completed
    ) const;
    bool findPath(
        double goalX, int maxTicks, int inputPeriod, int maxFrontier,
        double timeLimit, bool useBuckets, SearchOutput& output,
        std::vector<uint8_t>& inputs
    ) const;
    void freeState(void* state) const;
    void reset();

private:
    void* m_level = nullptr;
};

} // namespace visualgaps::gdlevelgen
