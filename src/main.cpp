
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

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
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

    // Draw a polygon with a colored fill and outline.
    void polygon(
        CCDrawNode* node,
        CCPoint* points,
        ccColor4F fill,
        ccColor4F border,
        float borderWidth = 1.5f
    ) {
        node->drawPolygon(
            points,
            4,
            fill,
            borderWidth,
            border
        );
    }

    // Draw an expanded hazard collision region.
    void drawHazard(GameObject* object) {
        if (!object)
            return;

        CCRect r = object->getObjectRect();

        if (r.size.width <= 0 || r.size.height <= 0)
            return;

        if (!m_player1)
            return;

        CCRect player = m_player1->getObjectRect();

        float px = player.size.width * 0.45f;
        float py = player.size.height * 0.45f;

        r.origin.x -= px;
        r.origin.y -= py;
        r.size.width += px * 2.0f;
        r.size.height += py * 2.0f;

        CCPoint points[4] = {
            ccp(r.getMinX(), r.getMinY()),
            ccp(r.getMinX(), r.getMaxY()),
            ccp(r.getMaxX(), r.getMaxY()),
            ccp(r.getMaxX(), r.getMinY())
        };

        polygon(
            m_fields->hazardNode,
            points,
            ccc4f(1.0f, 0.05f, 0.08f, 0.48f),
            ccc4f(1.0f, 0.25f, 0.25f, 0.95f),
            2.0f
        );
    }

    // Draw actual solid level objects as green reference areas.
    void drawSafeObject(GameObject* object) {
        if (!object)
            return;

        if (object->getType() != GameObjectType::Solid)
            return;

        CCRect r = object->getObjectRect();

        CCPoint points[4] = {
            ccp(r.getMinX(), r.getMinY()),
            ccp(r.getMinX(), r.getMaxY()),
            ccp(r.getMaxX(), r.getMaxY()),
            ccp(r.getMaxX(), r.getMinY())
        };

        polygon(
            m_fields->safeNode,
            points,
            ccc4f(0.10f, 0.95f, 0.25f, 0.20f),
            ccc4f(0.25f, 1.0f, 0.35f, 0.85f),
            1.5f
        );
    }

    // Draw the player with high contrast.
    void drawPlayer() {
        if (!m_player1 || m_player1->m_isDead)
            return;

        CCRect r = m_player1->getObjectRect();

        CCPoint points[4] = {
            ccp(r.getMinX(), r.getMinY()),
            ccp(r.getMinX(), r.getMaxY()),
            ccp(r.getMaxX(), r.getMaxY()),
            ccp(r.getMaxX(), r.getMinY())
        };

        // Dark outer outline.
        polygon(
            m_fields->outlineNode,
            points,
            ccc4f(0.0f, 0.0f, 0.0f, 0.0f),
            ccc4f(0.02f, 0.05f, 0.18f, 1.0f),
            7.0f
        );

        // White inner outline.
        polygon(
            m_fields->outlineNode,
            points,
            ccc4f(0.0f, 0.0f, 0.0f, 0.0f),
            ccc4f(1.0f, 1.0f, 1.0f, 1.0f),
            3.5f
        );

        // Bright cyan cube.
        polygon(
            m_fields->playerNode,
            points,
            ccc4f(0.0f, 0.75f, 1.0f, 0.95f),
            ccc4f(0.0f, 0.85f, 1.0f, 1.0f),
            1.0f
        );
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_objectLayer || !m_player1)
            return;

        m_fields->safeNode->clear();
        m_fields->hazardNode->clear();
        m_fields->playerNode->clear();
        m_fields->outlineNode->clear();

        if (!m_objects)
            return;

        for (unsigned int i = 0; i < m_objects->count(); i++) {
            auto object = typeinfo_cast<GameObject*>(
                m_objects->objectAtIndex(i)
            );

            if (!object || object->m_isDisabled)
                continue;

            auto type = object->getType();

            if (
                type == GameObjectType::Hazard ||
                type == GameObjectType::AnimatedHazard
            ) {
                drawHazard(object);
            }
            else if (type == GameObjectType::Solid) {
                drawSafeObject(object);
            }
        }

        drawPlayer();
    }
};
