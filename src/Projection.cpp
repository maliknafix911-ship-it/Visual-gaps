#include "Projection.hpp"

#include <vector>
#include <algorithm>
#include <cmath>
#include <limits>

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

// Player and trail move every frame; the expensive region geometry is
// refreshed on a slower cadence by PlayLayer.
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

    float minX = std::numeric_limits<float>::max();
    float minY = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();
    bool hasPoints = false;

    for (auto const& polygon : polygons) {
        if (polygon.size() < 3) continue;
        for (auto const& point : polygon) {
            minX = std::min(minX, point.x);
            minY = std::min(minY, point.y);
            maxX = std::max(maxX, point.x);
            maxY = std::max(maxY, point.y);
            hasPoints = true;
        }
    }
    if (!hasPoints || maxX <= minX || maxY <= minY) return;

    // Rasterize all forbidden polygons into one mask. Overlapping hazard
    // envelopes are therefore rendered as one continuous lethal region
    // rather than repeatedly alpha-blending on top of each other.
    constexpr float cellSize = 2.5f;
    const int columns = std::max(1, std::min(1024,
        static_cast<int>(std::ceil((maxX - minX) / cellSize))));
    const int rows = std::max(1, std::min(512,
        static_cast<int>(std::ceil((maxY - minY) / cellSize))));
    const float sx = (maxX - minX) / columns;
    const float sy = (maxY - minY) / rows;
    if (sx <= 0.f || sy <= 0.f) return;

    std::vector<unsigned char> occupied(
        static_cast<std::size_t>(columns) * rows, 0);

    for (auto const& polygon : polygons) {
        if (polygon.size() < 3) continue;
        float pMinX = polygon.front().x, pMaxX = pMinX;
        float pMinY = polygon.front().y, pMaxY = pMinY;
        for (auto const& point : polygon) {
            pMinX = std::min(pMinX, point.x);
            pMaxX = std::max(pMaxX, point.x);
            pMinY = std::min(pMinY, point.y);
            pMaxY = std::max(pMaxY, point.y);
        }
        int x0 = std::max(0, std::min(columns - 1,
            static_cast<int>((pMinX - minX) / sx)));
        int x1 = std::max(0, std::min(columns - 1,
            static_cast<int>((pMaxX - minX) / sx)));
        int y0 = std::max(0, std::min(rows - 1,
            static_cast<int>((pMinY - minY) / sy)));
        int y1 = std::max(0, std::min(rows - 1,
            static_cast<int>((pMaxY - minY) / sy)));

        for (int y = y0; y <= y1; ++y) {
            const float py = minY + (y + 0.5f) * sy;
            for (int x = x0; x <= x1; ++x) {
                const float px = minX + (x + 0.5f) * sx;
                bool inside = false;
                for (std::size_t i = 0, j = polygon.size() - 1;
                     i < polygon.size(); j = i++) {
                    auto const& a = polygon[i];
                    auto const& b = polygon[j];
                    const bool crosses = ((a.y > py) != (b.y > py)) &&
                        (px < (b.x - a.x) * (py - a.y) /
                         ((b.y - a.y) == 0.f ? 0.000001f : (b.y - a.y)) + a.x);
                    if (crosses) inside = !inside;
                }
                if (inside)
                    occupied[static_cast<std::size_t>(y) * columns + x] = 1;
            }
        }
    }

    const ccColor4F lethalFill = ccc4f(1.f, 0.02f, 0.04f, 0.26f);
    const ccColor4F noBorder = ccc4f(0.f, 0.f, 0.f, 0.f);
    for (int y = 0; y < rows; ++y) {
        int x = 0;
        while (x < columns) {
            while (x < columns &&
                !occupied[static_cast<std::size_t>(y) * columns + x]) ++x;
            const int start = x;
            while (x < columns &&
                occupied[static_cast<std::size_t>(y) * columns + x]) ++x;
            if (x > start) {
                drawRect(m_hazardNode,
                    CCRect(minX + start * sx, minY + y * sy,
                        (x - start) * sx, sy + 0.25f),
                    lethalFill, noBorder);
            }
        }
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

    // Reachability is a continuous area, not a set of individually outlined
    // boxes. Fill each sampled hitbox without drawing grid-like borders.
    m_safeNode->drawPolygon(
        points,
        4,
        // Keep overlapping reachable samples translucent. A high per-sample
        // alpha makes the overlap accumulate into an opaque cyan-looking blob.
        ccc4f(0.02f, 1.f, 0.08f, 0.035f),
        0.f,
        ccc4f(0.f, 0.f, 0.f, 0.f)
    );
}

void Projection::drawLethalPolygon(std::vector<CCPoint> const& points) {
    drawPolygon(m_hazardNode, points, ccc4f(1.f, 0.02f, 0.04f, 0.22f), ccc4f(1.f, 0.15f, 0.15f, 0.62f));
}

void Projection::drawSafeSamples(std::vector<CCRect> const& samples) {
    if (!m_safeNode || samples.empty()) return;

    float minX = samples.front().getMinX();
    float minY = samples.front().getMinY();
    float maxX = samples.front().getMaxX();
    float maxY = samples.front().getMaxY();
    for (auto const& r : samples) {
        minX = std::min(minX, r.getMinX());
        minY = std::min(minY, r.getMinY());
        maxX = std::max(maxX, r.getMaxX());
        maxY = std::max(maxY, r.getMaxY());
    }

    // Rasterize the union of surviving hitboxes, then merge each scanline
    // into spans. This removes the bright overlapping block appearance
    // without inventing a convex hull across unreachable gaps.
    float cell = 3.0f;
    const int columns = std::max(1, std::min(1024,
        static_cast<int>(std::ceil((maxX - minX) / cell))));
    const int rows = std::max(1, std::min(512,
        static_cast<int>(std::ceil((maxY - minY) / cell))));
    const float sx = (maxX - minX) / columns;
    const float sy = (maxY - minY) / rows;
    if (sx <= 0.f || sy <= 0.f) return;

    std::vector<unsigned char> occupied(
        static_cast<std::size_t>(columns) * rows, 0);
    for (auto const& r : samples) {
        int x0 = std::max(0, std::min(columns - 1,
            static_cast<int>((r.getMinX() - minX) / sx)));
        int x1 = std::max(0, std::min(columns - 1,
            static_cast<int>(std::ceil((r.getMaxX() - minX) / sx))));
        int y0 = std::max(0, std::min(rows - 1,
            static_cast<int>((r.getMinY() - minY) / sy)));
        int y1 = std::max(0, std::min(rows - 1,
            static_cast<int>(std::ceil((r.getMaxY() - minY) / sy))));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                occupied[static_cast<std::size_t>(y) * columns + x] = 1;
    }

    for (int y = 0; y < rows; ++y) {
        int x = 0;
        while (x < columns) {
            while (x < columns &&
                !occupied[static_cast<std::size_t>(y) * columns + x]) ++x;
            const int start = x;
            while (x < columns &&
                occupied[static_cast<std::size_t>(y) * columns + x]) ++x;
            if (x > start) {
                CCRect span(minX + start * sx, minY + y * sy,
                    (x - start) * sx, sy + 0.5f);
                drawRect(m_safeNode, span,
                    ccc4f(0.10f, 0.95f, 0.22f, 0.24f),
                    ccc4f(0.f, 0.f, 0.f, 0.f));
            }
        }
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

    // Merge the failed replay hitboxes into one occupancy union, matching the
    // safe-region renderer. This avoids the separate glowing-block appearance.
    std::vector<std::vector<CCPoint>> polygons;
    polygons.reserve(samples.size());
    for (auto const& rect : samples) {
        if (rect.size.width <= 0.f || rect.size.height <= 0.f) continue;
        polygons.push_back({
            ccp(rect.getMinX(), rect.getMinY()),
            ccp(rect.getMaxX(), rect.getMinY()),
            ccp(rect.getMaxX(), rect.getMaxY()),
            ccp(rect.getMinX(), rect.getMaxY())
        });
    }
    drawLethalPolygons(polygons);
}

void Projection::drawHitboxTrail(std::vector<CCRect> const& history) {
    if (!m_trailNode || history.empty()) return;

    // Draw the actual historical hitbox path as a continuous ribbon rather
    // than stacking translucent rectangles. Dense samples are interpolated
    // between recorded positions to keep the curve visually smooth.
    auto centerOf = [](CCRect const& r) {
        return ccp(r.getMidX(), r.getMidY());
    };

    for (std::size_t i = 0; i < history.size(); ++i) {
        auto const& rect = history[i];
        if (rect.size.width <= 0.f || rect.size.height <= 0.f) continue;

        CCPoint a = centerOf(rect);
        CCPoint b = centerOf(history[std::min(i + 1, history.size() - 1)]);
        float dx = b.x - a.x;
        float dy = b.y - a.y;
        float distance = std::sqrt(dx * dx + dy * dy);
        int steps = std::max(1, std::min(24,
            static_cast<int>(std::ceil(distance / 2.5f))));

        float progress = history.size() <= 1 ? 1.f :
            static_cast<float>(i) / static_cast<float>(history.size() - 1);
        float alpha = 0.06f + 0.26f * progress;
        float radius = std::max(2.f,
            std::min(rect.size.width, rect.size.height) * 0.46f);

        for (int step = 0; step <= steps; ++step) {
            float t = static_cast<float>(step) / steps;
            CCPoint p = ccp(a.x + dx * t, a.y + dy * t);
            m_trailNode->drawDot(
                p,
                radius,
                ccc4f(0.02f, 0.48f, 1.f, alpha)
            );
        }
    }
}
void Projection::drawLethalRegions(std::vector<CCRect> const& regions) {
    for (auto const& rect : regions) drawLethal(rect);
}

void Projection::drawSafeRegions(std::vector<CCRect> const& regions) {
    for (auto const& rect : regions) drawSafe(rect);
}
