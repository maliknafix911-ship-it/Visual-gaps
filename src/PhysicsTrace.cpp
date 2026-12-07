#include "PhysicsTrace.hpp"

#include <algorithm>
#include <cmath>

PhysicsTrace& getPhysicsTrace() {
    static PhysicsTrace trace;
    return trace;
}

void PhysicsTrace::clear() {
    m_samples.clear();
}

void PhysicsTrace::capture(PlayerObject* player, uint64_t tick) {
    if (!player)
        return;

    PhysicsSample sample;
    sample.tick = tick;
    sample.position = player->getPosition();
    sample.hitbox = player->getObjectRect();
    sample.velocityX = player->getCurrentXVelocity();
    sample.velocityY = player->getYVelocity();
    sample.rotation = player->getRotation();
    sample.activeMode = static_cast<int>(player->getActiveMode());

    sample.ship = player->m_isShip;
    sample.bird = player->m_isBird;
    sample.ball = player->m_isBall;
    sample.wave = player->m_isDart;
    sample.robot = player->m_isRobot;
    sample.spider = player->m_isSpider;
    sample.swing = player->m_isSwing;
    sample.upsideDown = player->m_isUpsideDown;
    sample.mini = player->m_isMini;
    sample.grounded = player->m_isOnGround;
    sample.dashing = player->m_isDashing;
    sample.dead = player->m_isDead;

    m_samples.push_back(sample);
    if (m_samples.size() > CAPACITY)
        m_samples.erase(m_samples.begin());
}

std::vector<PhysicsSample> const& PhysicsTrace::samples() const {
    return m_samples;
}

PhysicsSample const* PhysicsTrace::latest() const {
    return m_samples.empty() ? nullptr : &m_samples.back();
}

std::vector<CCPoint> PhysicsTrace::extrapolate(
    float stepSeconds,
    std::size_t steps
) const {
    std::vector<CCPoint> result;

    if (m_samples.empty() || stepSeconds <= 0.f || steps == 0)
        return result;

    auto const& last = m_samples.back();
    if (last.dead)
        return result;

    double vx = last.velocityX;
    double vy = last.velocityY;
    double ax = 0.0;
    double ay = 0.0;

    if (m_samples.size() >= 2) {
        auto const& previous = m_samples[m_samples.size() - 2];
        double tickDelta = static_cast<double>(last.tick - previous.tick);
        if (tickDelta > 0.0) {
            // Macro ticks advance in half-tick units; 240 Hz is the engine
            // sampling basis used by this mod's existing simulation work.
            double elapsed = tickDelta / 240.0;
            if (elapsed > 0.0) {
                ax = (last.velocityX - previous.velocityX) / elapsed;
                ay = (last.velocityY - previous.velocityY) / elapsed;
            }
        }
    }

    // Clamp noisy derivatives so a single portal/teleport transition does
    // not create an unbounded visual projection.
    ax = std::clamp(ax, -12000.0, 12000.0);
    ay = std::clamp(ay, -12000.0, 12000.0);

    CCPoint position = last.position;
    result.reserve(steps);

    for (std::size_t i = 0; i < steps; ++i) {
        vx += ax * stepSeconds;
        vy += ay * stepSeconds;

        position.x += static_cast<float>(vx * stepSeconds);
        position.y += static_cast<float>(vy * stepSeconds);

        if (!std::isfinite(position.x) || !std::isfinite(position.y))
            break;

        result.push_back(position);
    }

    return result;
}
