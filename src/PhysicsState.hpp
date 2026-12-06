#pragma once

#include <Geode/Geode.hpp>

using namespace geode::prelude;

// A live snapshot of the game-controlled state needed by the
// reachability simulator. This is observation only: it does not
// approximate or replace Geometry Dash's physics.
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
    float rotation = 0.f;
    float sizeScale = 1.f;
    bool upsideDown = false;

    static VisualGapsPlayerState capture(PlayerObject* player) {
        VisualGapsPlayerState state;

        if (!player)
            return state;

        state.valid = true;
        state.dead = player->m_isDead;
        state.position = player->getPosition();
        state.verticalVelocity = player->m_yVelocity;
        state.rotation = player->getRotation();
        state.sizeScale = player->m_vehicleSize;
        state.upsideDown = player->m_isUpsideDown;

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
