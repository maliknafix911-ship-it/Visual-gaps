
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

class $modify(VisualGapsPlayLayer, PlayLayer) {
    struct Fields {
        CCDrawNode* m_safeNode = nullptr;
        CCDrawNode* m_hazardNode = nullptr;
        CCDrawNode* m_pathNode = nullptr;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects))
            return false;

        m_fields->m_safeNode = CCDrawNode::create();
        m_fields->m_hazardNode = CCDrawNode::create();
        m_fields->m_pathNode = CCDrawNode::create();

        m_objectLayer->addChild(m_fields->m_safeNode, 9997);
        m_objectLayer->addChild(m_fields->m_hazardNode, 9998);
        m_objectLayer->addChild(m_fields->m_pathNode, 9999);

        return true;
    }

    void drawRect(
        CCDrawNode* node,
        CCRect rect,
        ccColor4F color
    ) {
        CCPoint vertices[4] = {
            ccp(rect.getMinX(), rect.getMinY()),
            ccp(rect.getMinX(), rect.getMaxY()),
            ccp(rect.getMaxX(), rect.getMaxY()),
            ccp(rect.getMaxX(), rect.getMinY())
        };

        node->drawPolygon(
            vertices,
            4,
            color,
            0.0f,
            ccc4f(0, 0, 0, 0)
        );
    }

    void drawSafeArea() {
        auto node = m_fields->m_safeNode;
        node->clear();

        auto director = CCDirector::sharedDirector();

        CCPoint origin = director->getVisibleOrigin();
        CCSize size = director->getVisibleSize();

        CCPoint bottomLeft = m_objectLayer->convertToNodeSpace(origin);
        CCPoint topRight = m_objectLayer->convertToNodeSpace(
            ccp(origin.x + size.width, origin.y + size.height)
        );

        CCRect area(
            bottomLeft.x,
            bottomLeft.y,
            topRight.x - bottomLeft.x,
            topRight.y - bottomLeft.y
        );

        // Green = currently projected safe/passable space.
        drawRect(
            node,
            area,
            ccc4f(0.15f, 0.85f, 0.25f, 0.28f)
        );
    }

    void drawHazards() {
        auto node = m_fields->m_hazardNode;
        node->clear();

        if (!m_objects || !m_player1)
            return;

        CCRect playerRect = m_player1->getObjectRect();

        float paddingX = playerRect.size.width * 0.45f;
        float paddingY = playerRect.size.height * 0.45f;

        for (unsigned int i = 0; i < m_objects->count(); i++) {
            auto object = typeinfo_cast<GameObject*>(
                m_objects->objectAtIndex(i)
            );

            if (!object || object->m_isDisabled)
                continue;

            auto type = object->getType();

            bool isHazard =
                type == GameObjectType::Hazard ||
                type == GameObjectType::AnimatedHazard;

            if (!isHazard)
                continue;

            CCRect rect = object->getObjectRect();

            // Expand the hazard by the player's collision-box size.
            // This shows danger before the player physically touches it.
            rect.origin.x -= paddingX;
            rect.origin.y -= paddingY;
            rect.size.width += paddingX * 2.0f;
            rect.size.height += paddingY * 2.0f;

            drawRect(
                node,
                rect,
                ccc4f(1.0f, 0.05f, 0.08f, 0.65f)
            );
        }
    }

    void drawPlayerPath() {
        auto node = m_fields->m_pathNode;
        node->clear();

        if (!m_player1 || m_player1->m_isDead)
            return;

        // Blue = player's current physical collision area.
        CCRect playerRect = m_player1->getObjectRect();

        drawRect(
            node,
            playerRect,
            ccc4f(0.05f, 0.55f, 1.0f, 0.65f)
        );
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_objectLayer || !m_player1)
            return;

        drawSafeArea();
        drawHazards();
        drawPlayerPath();
    }
};
