
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>

using namespace geode::prelude;

class $modify(VisualGaps, PlayLayer) {

    struct Fields {
        CCDrawNode* drawNode = nullptr;

        PlayerObject* holdPlayer = nullptr;
        PlayerObject* releasePlayer = nullptr;

        GameObject* hitObject = nullptr;

        bool simulating = false;
    };

    bool init(
        GJGameLevel* level,
        bool useReplay,
        bool dontCreateObjects
    ) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects))
            return false;

        m_fields->drawNode = CCDrawNode::create();
        m_fields->drawNode->setZOrder(1000);
        m_objectLayer->addChild(m_fields->drawNode);

        m_fields->holdPlayer =
            PlayerObject::create(1, 1, this, m_objectLayer, true);

        m_fields->releasePlayer =
            PlayerObject::create(1, 1, this, m_objectLayer, true);

        m_fields->holdPlayer->setVisible(false);
        m_fields->releasePlayer->setVisible(false);

        m_objectLayer->addChild(m_fields->holdPlayer);
        m_objectLayer->addChild(m_fields->releasePlayer);

        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {

        if (m_fields->simulating &&
            (player == m_fields->holdPlayer ||
             player == m_fields->releasePlayer)) {

            m_fields->hitObject = object;

            if (player)
                player->m_isDead = true;

            return;
        }

        PlayLayer::destroyPlayer(player, object);
    }

    void copyState(PlayerObject* src, PlayerObject* dst) {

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

    void drawPlayerArea(
        PlayerObject* player,
        ccColor4F fill,
        ccColor4F outline
    ) {

        CCRect rect = player->getObjectRect();

        CCPoint vertices[4] = {
            ccp(rect.getMinX(), rect.getMinY()),
            ccp(rect.getMinX(), rect.getMaxY()),
            ccp(rect.getMaxX(), rect.getMaxY()),
            ccp(rect.getMaxX(), rect.getMinY())
        };

        m_fields->drawNode->drawPolygon(
            vertices,
            4,
            fill,
            0.8f,
            outline
        );
    }

    void drawHazard(GameObject* object) {

        if (!object)
            return;

        CCRect rect = object->getObjectRect();

        constexpr float padding = 3.0f;

        CCPoint vertices[4] = {
            ccp(rect.getMinX() - padding,
                rect.getMinY() - padding),

            ccp(rect.getMinX() - padding,
                rect.getMaxY() + padding),

            ccp(rect.getMaxX() + padding,
                rect.getMaxY() + padding),

            ccp(rect.getMaxX() + padding,
                rect.getMinY() - padding)
        };

        m_fields->drawNode->drawPolygon(
            vertices,
            4,
            ccc4f(1.0f, 0.02f, 0.04f, 0.55f),
            2.0f,
            ccc4f(1.0f, 0.08f, 0.08f, 0.95f)
        );
    }

    void simulate(
        PlayerObject* sim,
        bool holding,
        ccColor4F safeColor,
        ccColor4F outlineColor
    ) {

        if (!m_player1 || !sim)
            return;

        copyState(m_player1, sim);

        m_fields->hitObject = nullptr;

        const int jumpButton =
            static_cast<int>(PlayerButton::Jump);

        if (holding) {
            sim->pushButton(PlayerButton::Jump);
            sim->m_holdingButtons[jumpButton] = true;
        }
        else {
            sim->releaseButton(PlayerButton::Jump);
            sim->m_holdingButtons[jumpButton] = false;
        }

        constexpr float dt = 1.0f / 240.0f;
        constexpr int maxSteps = 120;

        m_fields->simulating = true;

        for (int i = 0; i < maxSteps; ++i) {

            sim->m_holdingButtons[jumpButton] = holding;

            sim->update(dt);

            // Run the actual Geometry Dash collision routine.
            // ignoreDamage=false allows lethal collisions to be detected.
            this->checkCollisions(sim, dt, false);

            if (sim->m_isDead) {

                // Highlight the object responsible for the collision.
                if (m_fields->hitObject) {
                    drawHazard(m_fields->hitObject);
                }
                else {
                    drawPlayerArea(
                        sim,
                        ccc4f(1.0f, 0.0f, 0.0f, 0.55f),
                        ccc4f(1.0f, 0.1f, 0.1f, 1.0f)
                    );
                }

                break;
            }

            // Draw the predicted safe player region.
            drawPlayerArea(
                sim,
                safeColor,
                outlineColor
            );
        }

        m_fields->simulating = false;

        sim->m_isDead = false;
    }

    void postUpdate(float dt) {

        PlayLayer::postUpdate(dt);

        if (!m_fields->drawNode || !m_player1)
            return;

        m_fields->drawNode->clear();

        if (m_player1->m_isDead)
            return;

        // GREEN: predicted movement while holding jump.
        simulate(
            m_fields->holdPlayer,
            true,
            ccc4f(0.15f, 0.9f, 0.25f, 0.22f),
            ccc4f(0.1f, 0.8f, 0.2f, 0.8f)
        );

        // BLUE: predicted movement after releasing jump.
        simulate(
            m_fields->releasePlayer,
            false,
            ccc4f(0.05f, 0.45f, 1.0f, 0.22f),
            ccc4f(0.05f, 0.3f, 1.0f, 0.85f)
        );
    }
};
