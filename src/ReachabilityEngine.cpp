#include "ReachabilityEngine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_set>

namespace {
struct Branch {
    float x = 0.f, y = 0.f, vx = 0.f, vy = 0.f;
    bool upsideDown = false, grounded = false, inputWasDown = false;
};

bool overlaps(CCRect const& a, CCRect const& b) {
    return a.getMinX() < b.getMaxX() && a.getMaxX() > b.getMinX() &&
        a.getMinY() < b.getMaxY() && a.getMaxY() > b.getMinY();
}

bool circleOverlapsRect(CCPoint center, float radius, CCRect const& rect) {
    const float closestX = std::max(rect.getMinX(), std::min(center.x, rect.getMaxX()));
    const float closestY = std::max(rect.getMinY(), std::min(center.y, rect.getMaxY()));
    const float dx = center.x - closestX, dy = center.y - closestY;
    return dx * dx + dy * dy <= radius * radius;
}

bool hitsHazard(CCRect const& box, CollisionScanner const& scanner) {
    for (auto const& object : scanner.getObjects()) {
        if (!object.isLethal) continue;
        if (object.usesCircle) {
            // Match the game's radius-hazard centre test, conservatively
            // expanding by half the player's width.
            const float radius = object.collisionRadius + box.size.width * 0.5f;
            if (circleOverlapsRect(object.circleCenter, radius, box)) return true;
        } else if (overlaps(box, object.rect)) {
            return true;
        }
    }
    return false;
}

std::uint64_t stateKey(Branch const& s, float cell) {
    auto q = [cell](float v) -> std::int64_t {
        return static_cast<std::int64_t>(std::floor(v / cell));
    };
    std::uint64_t h = static_cast<std::uint64_t>(q(s.x));
    h = h * 1099511628211ULL ^ static_cast<std::uint64_t>(q(s.y));
    h = h * 1099511628211ULL ^ static_cast<std::uint64_t>(q(s.vy));
    h = h * 1099511628211ULL ^ static_cast<std::uint64_t>(s.upsideDown);
    h = h * 1099511628211ULL ^ static_cast<std::uint64_t>(s.grounded);
    h = h * 1099511628211ULL ^ static_cast<std::uint64_t>(s.inputWasDown);
    return h;
}
}

void ReachabilityEngine::clear() { m_samples.clear(); }

std::vector<ReachableSample> const& ReachabilityEngine::getSamples() const {
    return m_samples;
}

void ReachabilityEngine::project(
    VisualGapsPlayerState const& player, CCRect const& playerHitbox,
    CollisionScanner const& scanner, float dt, unsigned int steps
) {
    m_samples.clear();
    if (!player.valid || player.dead || dt <= 0.f || steps == 0 ||
        playerHitbox.size.width <= 0.f || playerHitbox.size.height <= 0.f)
        return;

    const float halfW = playerHitbox.size.width * 0.5f;
    const float halfH = playerHitbox.size.height * 0.5f;
    Branch initial;
    initial.x = player.position.x;
    initial.y = player.position.y;
    float forwardSpeed = std::fabs(player.horizontalVelocity);
    if (player.platformer) forwardSpeed = std::fabs(player.platformerHorizontalVelocity);
    else if (forwardSpeed < 1.f)
        forwardSpeed = std::fabs(player.playerSpeed * player.speedMultiplier);
    if (forwardSpeed < 1.f) forwardSpeed = 250.f;

    float direction = player.goingLeft ? -1.f : 1.f;
    initial.vx = player.platformer ? player.platformerHorizontalVelocity : direction * forwardSpeed;
    initial.vy = player.verticalVelocity;
    initial.upsideDown = player.upsideDown;
    initial.grounded = player.onGround;

    std::vector<Branch> frontier{initial};
    const float gravity = std::max(0.f, std::fabs(player.gravity)) *
        std::max(0.1f, player.gravityScale);
    const float speed = std::max(1.f, std::fabs(initial.vx));
    const float maxX = initial.x + speed * dt * static_cast<float>(steps) + 120.f;
    const float quantum = std::max(5.f, std::min(halfW, halfH) * 0.65f);

    for (unsigned int step = 1; step <= steps && !frontier.empty(); ++step) {
        std::vector<Branch> next;
        std::unordered_set<std::uint64_t> seen;
        next.reserve(frontier.size() * 2);
        for (auto const& current : frontier) {
            for (int input = 0; input < 2; ++input) {
                Branch b = current;
                const bool pressed = input != 0;
                const bool pressEdge = pressed && !b.inputWasDown;
                const float gSign = b.upsideDown ? 1.f : -1.f;
                switch (player.mode) {
                    case VisualGapsMode::Wave:
                        b.vy = (pressed ? 1.f : -1.f) * std::max(1.f, std::fabs(b.vx));
                        break;
                    case VisualGapsMode::Ship:
                        b.vy += gSign * gravity * dt;
                        if (pressed) b.vy -= gSign * 1150.f * dt;
                        b.vy = std::clamp(b.vy, -620.f, 620.f);
                        break;
                    case VisualGapsMode::Swing:
                        b.vy += gSign * gravity * dt;
                        if (pressed) b.vy -= gSign * 900.f * dt;
                        b.vy = std::clamp(b.vy, -650.f, 650.f);
                        break;
                    case VisualGapsMode::UFO:
                        b.vy += gSign * gravity * dt;
                        if (pressEdge) b.vy = -gSign * 430.f;
                        break;
                    case VisualGapsMode::Ball:
                        if (pressEdge) b.upsideDown = !b.upsideDown;
                        b.vy += (b.upsideDown ? 1.f : -1.f) * gravity * dt;
                        break;
                    case VisualGapsMode::Spider:
                        if (pressEdge) {
                            b.upsideDown = !b.upsideDown;
                            b.vy = b.upsideDown ? 420.f : -420.f;
                        }
                        break;
                    case VisualGapsMode::Cube:
                    case VisualGapsMode::Robot:
                        b.vy += gSign * gravity * dt;
                        if (pressEdge && b.grounded) {
                            b.vy = b.upsideDown ? -520.f : 520.f;
                            b.grounded = false;
                        }
                        break;
                    case VisualGapsMode::Unknown:
                        b.vy += gSign * gravity * dt;
                        break;
                }
                b.inputWasDown = pressed;
                b.x += b.vx * dt;
                b.y += b.vy * dt;
                if (b.x > maxX || b.x < initial.x - 16.f) continue;

                CCRect box(b.x - halfW, b.y - halfH, halfW * 2.f, halfH * 2.f);
                if (hitsHazard(box, scanner)) continue;
                if (!seen.insert(stateKey(b, quantum)).second) continue;
                next.push_back(b);
                m_samples.push_back({box, step});
            }
        }
        if (next.size() > 450) next.resize(450);
        frontier = std::move(next);
    }
}
