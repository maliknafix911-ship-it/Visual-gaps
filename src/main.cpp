#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

class $modify(TrajectoryPlayLayer, PlayLayer) {
    struct Fields {
        CCDrawNode* m_trajectoryNode = nullptr;
        PlayerObject* m_simPlayerHold = nullptr;
        PlayerObject* m_simPlayerRelease = nullptr;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        // Create draw node inside the object layer so it moves with the camera
        m_fields->m_trajectoryNode = CCDrawNode::create();
        m_fields->m_trajectoryNode->setZOrder(1000);
        m_objectLayer->addChild(m_fields->m_trajectoryNode);

        // Create two invisible dummy players for physics simulation
        m_fields->m_simPlayerHold = PlayerObject::create(1, 1, this, this, true);
        m_fields->m_simPlayerHold->setVisible(false);
        m_objectLayer->addChild(m_fields->m_simPlayerHold);

        m_fields->m_simPlayerRelease = PlayerObject::create(1, 1, this, this, true);
        m_fields->m_simPlayerRelease->setVisible(false);
        m_objectLayer->addChild(m_fields->m_simPlayerRelease);

        return true;
    }

    void copyPlayerState(PlayerObject* src, PlayerObject* dst) {
        dst->setPosition(src->getPosition());
        dst->setRotation(src->getRotation());
        dst->setScale(src->getScale());

        // Copy core physics velocities & states
        dst->m_yVelocity = src->m_yVelocity;
        dst->m_xVelocity = src->m_xVelocity;
        dst->m_isUpsideDown = src->m_isUpsideDown;
        dst->m_isOnGround = src->m_isOnGround;
        dst->m_isShip = src->m_isShip;
        dst->m_isBall = src->m_isBall;
        dst->m_isBird = src->m_isBird;
        dst->m_isDart = src->m_isDart;
        dst->m_isRobot = src->m_isRobot;
        dst->m_isSpider = src->m_isSpider;
        dst->m_isSwing = src->m_isSwing;
        dst->m_vehicleSize = src->m_vehicleSize;
        dst->m_playerSpeed = src->m_playerSpeed;
    }

    void simulatePath(PlayerObject* simPlayer, bool holding, ccColor4F fillColor, ccColor4F borderColor) {
        copyPlayerState(m_player1, simPlayer);

        if (holding) {
            simPlayer->pushButton(PlayerButton::Jump);
        } else {
            simPlayer->releaseButton(PlayerButton::Jump);
        }

        // Simulate 90 physics ticks ahead (at 240 TPS = 1/240s per step)
        constexpr float dt = 1.0f / 240.0f;
        constexpr int maxSteps = 90;

        for (int i = 0; i < maxSteps; ++i) {
            if (holding) {
                simPlayer->m_isHolding = true;
            }

            simPlayer->update(dt);

            // Check collisions against active solid blocks/hazards
            this->checkCollisions(simPlayer, dt, true);

            CCRect rect = simPlayer->getObjectRect();
            CCPoint verts[4] = {
                ccp(rect.getMinX(), rect.getMinY()),
                ccp(rect.getMinX(), rect.getMaxY()),
                ccp(rect.getMaxX(), rect.getMaxY()),
                ccp(rect.getMaxX(), rect.getMinY())
            };

            m_fields->m_trajectoryNode->drawPolygon(verts, 4, fillColor, 0.5f, borderColor);

            // Stop drawing this branch if the simulated player dies
            if (simPlayer->m_isDead) {
                simPlayer->m_isDead = false;
                break;
            }
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_fields->m_trajectoryNode || !m_player1 || m_player1->m_isDead) return;

        m_fields->m_trajectoryNode->clear();

        // Draw Hold Path (Green)
        simulatePath(
            m_fields->m_simPlayerHold,
            true,
            ccc4f(0.2f, 0.9f, 0.3f, 0.35f),
            ccc4f(0.1f, 0.6f, 0.2f, 0.8f)
        );

        // Draw Release Path (Blue)
        simulatePath(
            m_fields->m_simPlayerRelease,
            false,
            ccc4f(0.1f, 0.6f, 1.0f, 0.45f),
            ccc4f(0.05f, 0.3f, 0.7f, 0.9f)
        );
    }
};
