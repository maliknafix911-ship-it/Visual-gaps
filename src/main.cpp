
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

class $modify(VisualGaps, PlayLayer) {
    struct Fields {
        CCDrawNode* drawNode = nullptr;
        PlayerObject* simulationPlayer = nullptr;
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

        m_fields->simulationPlayer =
            PlayerObject::create(1, 1, this, m_objectLayer, true);

        m_fields->simulationPlayer->setVisible(false);
        m_objectLayer->addChild(m_fields->simulationPlayer);

        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (m_fields->simulating ||
            player == m_fields->simulationPlayer) {

            if (player)
                player->m_isDead = true;

            return;
        }

        PlayLayer::destroyPlayer(player, object);
    }

    void copyState(PlayerObject* source, PlayerObject* target) {
        target->setPosition(source->getPosition());
        target->m_position = source->m_position;
        target->setRotation(source->getRotation());
        target->setScale(source->getScale());

        target->m_yVelocity = source->m_yVelocity;
        target->m_platformerXVelocity = source->m_platformerXVelocity;
        target->m_speedMultiplier = source->m_speedMultiplier;
        target->m_gravityMod = source->m_gravityMod;
        target->m_gravity = source->m_gravity;

        target->m_isUpsideDown = source->m_isUpsideDown;
        target->m_isOnGround = source->m_isOnGround;
        target->m_isOnSlope = source->m_isOnSlope;
        target->m_wasOnSlope = source->m_wasOnSlope;
        target->m_slopeVelocity = source->m_slopeVelocity;

        target->m_isShip = source->m_isShip;
        target->m_isBall = source->m_isBall;
        target->m_isBird = source->m_isBird;
        target->m_isDart = source->m_isDart;
        target->m_isRobot = source->m_isRobot;
        target->m_isSpider = source->m_isSpider;
        target->m_isSwing = source->m_isSwing;
        target->m_isPlatformer = source->m_isPlatformer;
        target->m_isDashing = source->m_isDashing;
        target->m_isGoingLeft = source->m_isGoingLeft;
        target->m_isSideways = source->m_isSideways;

        target->m_vehicleSize = source->m_vehicleSize;
        target->m_playerSpeed = source->m_playerSpeed;
        target->m_isDead = false;
    }

    void drawTrail(CCPoint from, CCPoint to) {
        // Soft yellow glow
        m_fields->drawNode->drawSegment(
            from, to, 8.0f,
            ccc4f(1.0f, 0.75f, 0.05f, 0.18f)
        );

        // Orange trail
        m_fields->drawNode->drawSegment(
            from, to, 5.0f,
            ccc4f(1.0f, 0.35f, 0.02f, 0.55f)
        );

        // Red center
        m_fields->drawNode->drawSegment(
            from, to, 2.0f,
            ccc4f(1.0f, 0.08f, 0.02f, 0.95f)
        );
    }

    void drawPredictedPlayer(PlayerObject* player) {
        CCRect rect = player->getObjectRect();

        float size = std::max(rect.size.width, rect.size.height);
        CCPoint center = ccp(rect.getMidX(), rect.getMidY());

        float half = size * 0.5f;

        CCPoint vertices[4] = {
            ccp(center.x - half, center.y - half),
            ccp(center.x - half, center.y + half),
            ccp(center.x + half, center.y + half),
            ccp(center.x + half, center.y - half)
        };

        // Blue predicted player box with red outline
        m_fields->drawNode->drawPolygon(
            vertices,
            4,
            ccc4f(0.0f, 0.75f, 1.0f, 0.65f),
            2.5f,
            ccc4f(1.0f, 0.15f, 0.12f, 0.95f)
        );
    }

    void simulateTrajectory() {
        if (!m_player1 || !m_fields->simulationPlayer)
            return;

        PlayerObject* sim = m_fields->simulationPlayer;

        copyState(m_player1, sim);

        int jumpButton = static_cast<int>(PlayerButton::Jump);

        bool holding =
            m_player1->m_holdingButtons[jumpButton];

        if (holding) {
            sim->pushButton(PlayerButton::Jump);
            sim->m_holdingButtons[jumpButton] = true;
        }
        else {
            sim->releaseButton(PlayerButton::Jump);
            sim->m_holdingButtons[jumpButton] = false;
        }

        constexpr float dt = 1.0f / 240.0f;
        constexpr int steps = 120;

        CCPoint previous = sim->getPosition();

        m_fields->simulating = true;

        for (int i = 0; i < steps; ++i) {
            sim->m_holdingButtons[jumpButton] = holding;

            sim->update(dt);
            this->checkCollisions(sim, dt, true);

            CCPoint current = sim->getPosition();

            drawTrail(previous, current);

            previous = current;

            if (sim->m_isDead)
                break;
        }

        m_fields->simulating = false;

        if (sim->m_isDead)
            sim->m_isDead = false;

        drawPredictedPlayer(sim);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_fields->drawNode || !m_player1)
            return;

        m_fields->drawNode->clear();

        if (m_player1->m_isDead)
            return;

        simulateTrajectory();
    }
};
