
#include "Projection.hpp"

#include <algorithm>

bool Projection::init(CCNode* parent) {
    if (!parent)
        return false;

    m_safeNode = CCDrawNode::create();
    m_hazardNode = CCDrawNode::create();
    m_trailNode = CCDrawNode::create();
    m_playerNode = CCDrawNode::create();
    m_outlineNode = CCDrawNode::create();

    if (
        !m_safeNode ||
        !m_hazardNode ||
        !m_trailNode ||
        !m_playerNode ||
        !m_outlineNode
    ) {
        return false;
    }

    m_safeNode->setZOrder(9995);
    m_hazardNode->setZOrder(9996);
    m_trailNode->setZOrder(9997);
    m_playerNode->setZOrder(9998);
    m_outlineNode->setZOrder(9999);

    parent->addChild(m_safeNode);
    parent->addChild(m_hazardNode);
    parent->addChild(m_trailNode);
    parent->addChild(m_playerNode);
    parent->addChild(m_outlineNode);

    return true;
}

void Projection::clear() {
    if (m_safeNode)
        m_safeNode->clear();

    if (m_hazardNode)
        m_hazardNode->clear();

    if (m_trailNode)
        m_trailNode->clear();

    if (m_playerNode)
        m_playerNode->clear();

    if (m_outlineNode)
        m_outlineNode->clear();
}

void Projection::drawRect(
    CCDrawNode* node,
    CCRect const& rect,
    ccColor4F fill,
    ccColor4F border
) {
    if (
        !node ||
        rect.size.width <= 0.f ||
        rect.size.height <= 0.f
    ) {
        return;
    }

    CCPoint points[4] = {
        ccp(rect.getMinX(), rect.getMinY()),
        ccp(rect.getMinX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMinY())
    };

    node->drawPolygon(
        points,
        4,
        fill,
        1.f,
        border
    );
}

void Projection::drawPolygon(
    CCDrawNode* node,
    std::vector<CCPoint> const& points,
    ccColor4F fill,
    ccColor4F border
) {
    if (!node || points.size() < 3)
        return;

    node->drawPolygon(
        const_cast<CCPoint*>(points.data()),
        static_cast<unsigned int>(points.size()),
        fill,
        1.f,
        border
    );
}

void Projection::drawLethal(CCRect const& rect) {
    drawRect(
        m_hazardNode,
        rect,
        ccc4f(1.f, 0.02f, 0.04f, 0.42f),
        ccc4f(1.f, 0.15f, 0.15f, 0.9f)
    );
}

void Projection::drawSafe(CCRect const& rect) {
    drawRect(
        m_safeNode,
        rect,
        ccc4f(0.05f, 1.f, 0.2f, 0.3f),
        ccc4f(0.15f, 1.f, 0.35f, 0.8f)
    );
}

void Projection::drawLethalPolygon(
    std::vector<CCPoint> const& points
) {
    drawPolygon(
        m_hazardNode,
        points,
        ccc4f(1.f, 0.02f, 0.04f, 0.42f),
        ccc4f(1.f, 0.15f, 0.15f, 0.9f)
    );
}

void Projection::drawSafePolygon(
    std::vector<CCPoint> const& points
) {
    drawPolygon(
        m_safeNode,
        points,
        ccc4f(0.05f, 1.f, 0.2f, 0.3f),
        ccc4f(0.15f, 1.f, 0.35f, 0.8f)
    );
}

void Projection::drawPlayer(CCRect const& rect) {
    drawRect(
        m_playerNode,
        rect,
        ccc4f(0.015f, 0.035f, 0.16f, 1.f),
        ccc4f(0.f, 0.f, 0.f, 0.f)
    );

    drawRect(
        m_outlineNode,
        rect,
        ccc4f(0.f, 0.f, 0.f, 0.f),
        ccc4f(0.f, 0.85f, 1.f, 1.f)
    );
}

void Projection::drawHitboxTrail(
    std::vector<CCRect> const& history
) {
    if (!m_trailNode || history.size() < 2)
        return;

    for (std::size_t i = 1; i < history.size(); i++) {
        auto const& previous = history[i - 1];
        auto const& current = history[i];

        float alpha =
            0.08f +
            0.42f *
            static_cast<float>(i) /
            static_cast<float>(history.size() - 1);

        float minX = std::min(
            previous.getMinX(),
            current.getMinX()
        );

        float minY = std::min(
            previous.getMinY(),
            current.getMinY()
        );

        float maxX = std::max(
            previous.getMaxX(),
            current.getMaxX()
        );

        float maxY = std::max(
            previous.getMaxY(),
            current.getMaxY()
        );

        CCRect segment(
            minX,
            minY,
            maxX - minX,
            maxY - minY
        );

        drawRect(
            m_trailNode,
            segment,
            ccc4f(0.05f, 0.35f, 1.f, alpha),
            ccc4f(0.1f, 0.65f, 1.f, alpha)
        );
    }
}

void Projection::drawLethalRegions(
    std::vector<CCRect> const& regions
) {
    for (auto const& rect : regions)
        drawLethal(rect);
}

void Projection::drawSafeRegions(
    std::vector<CCRect> const& regions
) {
    for (auto const& rect : regions)
        drawSafe(rect);
}
