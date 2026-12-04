#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

class $modify(TrajectoryPlayLayer, PlayLayer) {
    struct Fields {
        CCDrawNode* m_trajectoryNode = nullptr;
        PlayerObject* m_simPlayerHold = nullptr;
        PlayerObject* m_simPlayerRelease = nullptr;
        bool m_isSimulating = false;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        m_fields->m_trajectoryNode = CCDrawNode::create();
        m_fields->m_trajectoryNode->setZOrder(1000);
        m_objectLayer->addChild(m_fields->m_trajectoryNode);

        m_fields->m_simPlayerHold = PlayerObject::create(1, 1, this, m_objectLayer, true);
        m_fields->m_simPlayerHold->setVisible(false);
        m_objectLayer->addChild(m_fields->m_simPlayerHold);

        m_fields->m_simPlayerRelease = PlayerObject::create(1, 1, this, m_objectLayer, true);
        m_fields->m_simPlayerRelease->setVisible(false);
        m_objectLayer->addChild(m_fields->m_simPlayerRelease);

        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (m_fields->m_isSimulating || player == m_fields->m_simPlayerHold || player == m_fields->m_simPlayerRelease) {
            if (player) player->m_isDead = true;
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void copyPlayerState(PlayerObject* src, PlayerObject* dst) {
        dst->setPosition(src->getPosition());
        dst->m_position = src->m_position;
        dst->setRotation(src->getRotation());
        dst->setScale(src->getScale());

        dst->m_yVelocity = src->m_yVelocity;
        dst->m_platformerXVelocity = src->m_platformerXVelocity;
        dst->m_speedMultiplier = src->m_speedMultiplier;
        dst->m_gravityMod = src->m_gravityMod;
        dst->m_gravity = src->m_gravity;
        dst->m_isUpsideDown = src->m_isUpsideDown;
        dst->m_isOnGround = src->m_isOnGround;
        dst->m_isOnSlope = src->m_isOnSlope;
        dst->m_wasOnSlope = src->m_wasOnSlope;
        dst->m_slopeVelocity = src->m_slopeVelocity;

        dst->m_isShip = src->m_isShip;
        dst->m_isBall = src->m_isBall;
        dst->m_isBird = src->m_isBird;
        dst->m_isDart = src->m_isDart;
        dst->m_isRobot = src->m_isRobot;
        dst->m_isSpider = src->m_isSpider;
        dst->m_isSwing = src->m_isSwing;
        dst->m_isPlatformer = src->m_isPlatformer;
        dst->m_isDashing = src->m_isDashing;
        dst->m_isGoingLeft = src->m_isGoingLeft;
        dst->m_isSideways = src->m_isSideways;

        dst->m_vehicleSize = src->m_vehicleSize;
        dst->m_playerSpeed = src->m_playerSpeed;
        dst->m_isDead = false;
    }

    void simulatePath(PlayerObject* simPlayer, bool holding, ccColor4F fillColor, ccColor4F borderColor) {
        copyPlayerState(m_player1, simPlayer);

        int jumpBtn = static_cast<int>(PlayerButton::Jump);
        if (holding) {
            simPlayer->pushButton(PlayerButton::Jump);
            simPlayer->m_holdingButtons[jumpBtn] = true;
        } else {
            simPlayer->releaseButton(PlayerButton::Jump);
            simPlayer->m_holdingButtons[jumpBtn] = false;
        }

        constexpr float dt = 1.0f / 240.0f;
        constexpr int maxSteps = 90;

        m_fields->m_isSimulating = true;
        for (int i = 0; i < maxSteps; ++i) {
            simPlayer->m_holdingButtons[jumpBtn] = holding;
            simPlayer->update(dt);
            this->checkCollisions(simPlayer, dt, true);

            CCRect rect = simPlayer->getObjectRect();
            CCPoint verts[4] = {
                ccp(rect.getMinX(), rect.getMinY()),
                ccp(rect.getMinX(), rect.getMaxY()),
                ccp(rect.getMaxX(), rect.getMaxY()),
                ccp(rect.getMaxX(), rect.getMinY())
            };

            m_fields->m_trajectoryNode->drawPolygon(verts, 4, fillColor, 0.5f, borderColor);

            if (simPlayer->m_isDead) {
                simPlayer->m_isDead = false;
                break;
            }
        }
        m_fields->m_isSimulating = false;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_fields->m_trajectoryNode || !m_player1 || m_player1->m_isDead) return;

        m_fields->m_trajectoryNode->clear();

        // Hold path (Green)
        simulatePath(
            m_fields->m_simPlayerHold,
            true,
            ccc4f(0.2f, 0.9f, 0.3f, 0.35f),
            ccc4f(0.1f, 0.6f, 0.2f, 0.8f)
        );

        // Release path (Blue)
        simulatePath(
            m_fields->m_simPlayerRelease,
            false,
            ccc4f(0.1f, 0.6f, 1.0f, 0.45f),
            ccc4f(0.05f, 0.3f, 0.7f, 0.9f)
        );
    }
};
