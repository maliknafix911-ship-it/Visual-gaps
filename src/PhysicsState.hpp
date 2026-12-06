#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

// Observed live state used as the starting point for the reachability engine.
// This is a snapshot only; it deliberately does not pretend to simulate physics.
enum class VisualGapsMode {
    Cube,
    Ship,
    Ball,
    UFO,
    Wave,
    Robot,
    Spider,
    Swing,
    Unknown
};

struct VisualGapsPlayerState {
    bool valid = false;
    bool dead = false;
    VisualGapsMode mode = VisualGapsMode::Unknown;

    CCPoint position = CCPointZero;
    float verticalVelocity = 0.f;
    float horizontalVelocity = 0.f;
    float rotation = 0.f;

    float sizeScale = 1.f;
    float gravityScale = 1.f;
    float gravity = 0.f;
    float speedMultiplier = 1.f;
    float playerSpeed = 1.f;

    float platformerHorizontalVelocity = 0.f;
    float dashVelocityX = 0.f;
    float dashVelocityY = 0.f;

    bool upsideDown = false;
    bool mini = false;
    bool onGround = false;
    bool sideways = false;
    bool goingLeft = false;
    bool platformer = false;
    bool dashing = false;
    bool holdingLeft = false;
    bool holdingRight = false;

    static VisualGapsPlayerState capture(PlayerObject* player) {
        VisualGapsPlayerState state;

        if (!player)
            return state;

        state.valid = true;
        state.dead = player->m_isDead;
        state.position = player->getPosition();
        state.verticalVelocity = static_cast<float>(player->m_yVelocity);
        state.horizontalVelocity =
            static_cast<float>(player->getCurrentXVelocity());
        state.rotation = player->getRotation();

        state.sizeScale = player->m_vehicleSize;
        state.mini = player->m_vehicleSize != 1.f;
        state.gravityScale = player->m_gravityMod;
        state.gravity = static_cast<float>(player->m_gravity);
        state.speedMultiplier =
            static_cast<float>(player->m_speedMultiplier);
        state.playerSpeed = player->m_playerSpeed;

        state.platformerHorizontalVelocity =
            static_cast<float>(player->m_platformerXVelocity);
        state.dashVelocityX = static_cast<float>(player->m_dashX);
        state.dashVelocityY = static_cast<float>(player->m_dashY);

        state.upsideDown = player->m_isUpsideDown;
        state.onGround = player->m_isOnGround;
        state.sideways = player->m_isSideways;
        state.goingLeft = player->m_isGoingLeft;
        state.platformer = player->m_isPlatformer;
        state.dashing = player->m_isDashing;
        state.holdingLeft = player->m_holdingLeft;
        state.holdingRight = player->m_holdingRight;

        if (player->m_isShip)
            state.mode = VisualGapsMode::Ship;
        else if (player->m_isBall)
            state.mode = VisualGapsMode::Ball;
        else if (player->m_isBird)
            state.mode = VisualGapsMode::UFO;
        else if (player->m_isDart)
            state.mode = VisualGapsMode::Wave;
        else if (player->m_isRobot)
            state.mode = VisualGapsMode::Robot;
        else if (player->m_isSpider)
            state.mode = VisualGapsMode::Spider;
        else if (player->m_isSwing)
            state.mode = VisualGapsMode::Swing;
        else
            state.mode = VisualGapsMode::Cube;

        return state;
    }
};
