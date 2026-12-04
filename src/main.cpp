
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

class $modify(VisualGapsPlayLayer, PlayLayer) {
    struct Fields {
        CCDrawNode* safeNode = nullptr;
        CCDrawNode* hazardNode = nullptr;
        CCDrawNode* playerNode = nullptr;
        CCDrawNode* outlineNode = nullptr;
    };

    bool init(
        GJGameLevel* level,
        bool useReplay,
        bool dontCreateObjects
    ) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects))
            return false;

        auto addLayer = [&](CCDrawNode*& node, int z) {
            node = CCDrawNode::create();
            node->setZOrder(z);
            m_objectLayer->addChild(node);
        };

        addLayer(m_fields->safeNode, 9996);
        addLayer(m_fields->hazardNode, 9997);
        addLayer(m_fields->playerNode, 9998);
        addLayer(m_fields->outlineNode, 9999);

        return true;
    }

    void drawPlayer() {
        if (!m_player1 || m_player1->m_isDead)
            return;

        CCPoint pos = m_player1->getPosition();

        float angle = CC_DEGREES_TO_RADIANS(
            m_player1->getRotation()
        );

        float w = m_player1->getContentSize().width *
            m_player1->getScaleX() * 0.5f;

        float h = m_player1->getContentSize().height *
            m_player1->getScaleY() * 0.5f;

        CCPoint corners[4] = {
            ccp(-w, -h),
            ccp(-w, h),
            ccp(w, h),
            ccp(w, -h)
        };

        CCPoint points[4];

        for (int i = 0; i < 4; i++) {
            float x = corners[i].x;
            float y = corners[i].y;

            points[i] = ccp(
                pos.x + x * cosf(angle) - y * sinf(angle),
                pos.y + x * sinf(angle) + y * cosf(angle)
            );
        }

        // Cyan edge, no white outline.
        m_fields->outlineNode->drawPolygon(
            points,
            4,
            ccc4f(0, 0, 0, 0),
            2.0f,
            ccc4f(0.0f, 0.85f, 1.0f, 1.0f)
        );

        // Solid navy blue cube projection.
        m_fields->playerNode->drawPolygon(
            points,
            4,
            ccc4f(0.015f, 0.035f, 0.16f, 1.0f),
            0.0f,
            ccc4f(0, 0, 0, 0)
        );
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_fields->playerNode)
            return;

        m_fields->safeNode->clear();
        m_fields->hazardNode->clear();
        m_fields->playerNode->clear();
        m_fields->outlineNode->clear();

        drawPlayer();
    }
};
