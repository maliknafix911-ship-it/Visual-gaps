#include "Projection.hpp"

#include <vector>
#include <algorithm>
#include <cmath>

bool Projection::init(CCNode* parent) {
    if (!parent) return false;
    m_safeNode = CCDrawNode::create();
    m_hazardNode = CCDrawNode::create();
    m_trailNode = CCDrawNode::create();
    m_playerNode = CCDrawNode::create();
    m_outlineNode = CCDrawNode::create();
    if (!m_safeNode || !m_hazardNode || !m_trailNode || !m_playerNode || !m_outlineNode) return false;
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
    clearFrame();
    clearRegions();
}

void Projection::clearFrame() {
    if (m_trailNode) m_trailNode->clear();
    if (m_playerNode) m_playerNode->clear();
    if (m_outlineNode) m_outlineNode->clear();
}

void Projection::clearRegions() {
    if (m_safeNode) m_safeNode->clear();
    if (m_hazardNode) m_hazardNode->clear();
}

void Projection::drawRect(CCDrawNode* node, CCRect const& rect, ccColor4F fill, ccColor4F border) {
    if (!node || rect.size.width <= 0.f || rect.size.height <= 0.f) return;
    CCPoint points[4] = {
        ccp(rect.getMinX(), rect.getMinY()), ccp(rect.getMinX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMaxY()), ccp(rect.getMaxX(), rect.getMinY())
    };
    node->drawPolygon(points, 4, fill, 1.f, border);
}

void Projection::drawPolygon(CCDrawNode* node, std::vector<CCPoint> const& points, ccColor4F fill, ccColor4F border) {
    if (!node || points.size() < 3) return;
    node->drawPolygon(const_cast<CCPoint*>(points.data()), static_cast<unsigned int>(points.size()), fill, 1.f, border);
}

void Projection::drawLethal(CCRect const& rect) {
    drawRect(m_hazardNode, rect, ccc4f(1.f, 0.02f, 0.04f, 0.22f), ccc4f(1.f, 0.15f, 0.15f, 0.62f));
}

void Projection::drawLethalPolygons(
    std::vector<std::vector<CCPoint>> const& polygons
) {
    if (!m_hazardNode || polygons.empty()) return;

    // Draw the expanded collision envelopes as vector polygons. The previous
    // implementation rasterized them into a capped 2.5-unit occupancy grid,
    // which introduced visible scanline/block edges and discarded geometric
    // precision. Keeping the source polygons avoids that resolution ceiling.
    const ccColor4F fill = ccc4f(1.f, 0.02f, 0.04f, 0.16f);
    const ccColor4F edge = ccc4f(1.f, 0.16f, 0.18f, 0.38f);

    for (auto const& polygon : polygons) {
        if (polygon.size() < 3) continue;
        m_hazardNode->drawPolygon(
            const_cast<CCPoint*>(polygon.data()),
            static_cast<unsigned int>(polygon.size()),
            fill,
            0.f,
            edge
        );
    }
}

void Projection::drawSafe(CCRect const& rect) {
    if (!m_safeNode || rect.size.width <= 0.f || rect.size.height <= 0.f)
        return;

    CCPoint points[4] = {
        ccp(rect.getMinX(), rect.getMinY()),
        ccp(rect.getMinX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMinY())
    };

    m_safeNode->drawPolygon(
        points, 4, ccc4f(0.02f, 1.f, 0.08f, 0.035f),
        0.f, ccc4f(0.f, 0.f, 0.f, 0.f)
    );
}

void Projection::drawLethalPolygon(std::vector<CCPoint> const& points) {
    drawPolygon(m_hazardNode, points, ccc4f(1.f, 0.02f, 0.04f, 0.16f), ccc4f(1.f, 0.15f, 0.15f, 0.45f));
}

void Projection::drawSafeSamples(std::vector<CCRect> const& samples) {
    if (!m_safeNode || samples.empty()) return;

    // This remains a legacy diagnostic path for recorded traces. The main
    // geometry-first hazard projection no longer depends on this raster path.
    for (auto const& r : samples) {
        if (r.size.width <= 0.f || r.size.height <= 0.f) continue;
        CCPoint points[4] = {
            ccp(r.getMinX(), r.getMinY()), ccp(r.getMinX(), r.getMaxY()),
            ccp(r.getMaxX(), r.getMaxY()), ccp(r.getMaxX(), r.getMinY())
        };
        m_safeNode->drawPolygon(
            points, 4, ccc4f(0.10f, 0.95f, 0.22f, 0.035f),
            0.f, ccc4f(0.f, 0.f, 0.f, 0.f)
        );
    }
}

void Projection::drawSafePolygon(std::vector<CCPoint> const& points) {
    drawPolygon(m_safeNode, points, ccc4f(0.02f, 1.f, 0.08f, 0.12f), ccc4f(0.35f, 1.f, 0.25f, 0.95f));
}

void Projection::drawPlayer(CCRect const& rect) {
    if (!m_playerNode || !m_outlineNode || rect.size.width <= 0.f || rect.size.height <= 0.f) return;
    CCPoint points[4] = {
        ccp(rect.getMinX(), rect.getMinY()), ccp(rect.getMinX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMaxY()), ccp(rect.getMaxX(), rect.getMinY())
    };
    m_playerNode->drawPolygon(points, 4, ccc4f(0.005f, 0.025f, 0.12f, 0.96f), 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
    m_outlineNode->drawPolygon(points, 4, ccc4f(0.f, 0.f, 0.f, 0.f), 3.f, ccc4f(0.0f, 0.9f, 1.f, 1.f));
}

void Projection::drawLethalSamples(std::vector<CCRect> const& samples) {
    if (!m_hazardNode || samples.empty()) return;

    for (auto const& rect : samples) {
        if (rect.size.width <= 0.f || rect.size.height <= 0.f) continue;
        CCPoint points[4] = {
            ccp(rect.getMinX(), rect.getMinY()),
            ccp(rect.getMaxX(), rect.getMinY()),
            ccp(rect.getMaxX(), rect.getMaxY()),
            ccp(rect.getMinX(), rect.getMaxY())
        };
        m_hazardNode->drawPolygon(
            points, 4, ccc4f(1.f, 0.02f, 0.04f, 0.025f),
            0.f, ccc4f(0.f, 0.f, 0.f, 0.f)
        );
    }
}

void Projection::drawHitboxTrail(std::vector<CCRect> const& history) {
    if (!m_trailNode || history.empty()) return;

    // Stamp the actual player hitbox along its recorded positions. Interpolate
    // between frame samples so fast movement does not leave gaps in the trail.
    for (std::size_t i = 0; i < history.size(); ++i) {
        auto const& current = history[i];
        if (current.size.width <= 0.f || current.size.height <= 0.f) continue;

        float progress = history.size() <= 1 ? 1.f :
            static_cast<float>(i) / static_cast<float>(history.size() - 1);
        float alpha = 0.025f + 0.15f * progress;

        auto drawStamp = [&](float x, float y, float width, float height) {
            CCPoint corners[4] = {
                ccp(x, y), ccp(x, y + height),
                ccp(x + width, y + height), ccp(x + width, y)
            };
            m_trailNode->drawPolygon(
                corners, 4,
                ccc4f(0.02f, 0.42f, 1.f, alpha),
                0.7f, ccc4f(0.12f, 0.68f, 1.f, alpha * 1.8f)
            );
        };

        if (i == 0) {
            drawStamp(current.origin.x, current.origin.y,
                current.size.width, current.size.height);
            continue;
        }

        auto const& previous = history[i - 1];
        float dx = current.getMidX() - previous.getMidX();
        float dy = current.getMidY() - previous.getMidY();
        float distance = std::sqrt(dx * dx + dy * dy);
        int steps = std::max(1, std::min(32,
            static_cast<int>(std::ceil(distance / 2.f))));

        for (int step = 1; step <= steps; ++step) {
            float t = static_cast<float>(step) / static_cast<float>(steps);
            float x = previous.origin.x +
                (current.origin.x - previous.origin.x) * t;
            float y = previous.origin.y +
                (current.origin.y - previous.origin.y) * t;
            float w = previous.size.width +
                (current.size.width - previous.size.width) * t;
            float h = previous.size.height +
                (current.size.height - previous.size.height) * t;
            drawStamp(x, y, w, h);
        }
    }
}

void Projection::drawLethalRegions(std::vector<CCRect> const& regions) {
    for (auto const& rect : regions) drawLethal(rect);
}

void Projection::drawSafeRegions(std::vector<CCRect> const& regions) {
    for (auto const& rect : regions) drawSafe(rect);
}
