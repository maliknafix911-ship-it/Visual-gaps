#pragma once

#include <Geode/Geode.hpp>
#include <cstdint>
#include <vector>

using namespace geode::prelude;

// A sample taken from the live Geometry Dash player after an engine tick.
// These values come from PlayerObject itself, not guessed movement constants.
struct PhysicsSample {
    uint64_t tick = 0;
    CCPoint position = CCPointZero;
    CCRect hitbox;
    double velocityX = 0.0;
    double velocityY = 0.0;
    float rotation = 0.f;
    int activeMode = 0;

    bool ship = false;
    bool bird = false;
    bool ball = false;
    bool wave = false;
    bool robot = false;
    bool spider = false;
    bool swing = false;
    bool upsideDown = false;
    bool mini = false;
    bool grounded = false;
    bool dashing = false;
    bool dead = false;
};

class PhysicsTrace {
public:
    static constexpr std::size_t CAPACITY = 240;

    void clear();
    void capture(PlayerObject* player, uint64_t tick);

    std::vector<PhysicsSample> const& samples() const;
    PhysicsSample const* latest() const;

    // Short-horizon extrapolation from measured engine velocities and
    // accelerations. This is explicitly a local estimate, not a replacement
    // for Geometry Dash's collision/trigger simulation.
    std::vector<CCPoint> extrapolate(float stepSeconds, std::size_t steps) const;

private:
    std::vector<PhysicsSample> m_samples;
};

PhysicsTrace& getPhysicsTrace();
