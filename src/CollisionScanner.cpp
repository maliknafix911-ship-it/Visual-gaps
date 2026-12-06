#include "CollisionScanner.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
CCRect paddedRect(CCRect const& rect, float padding) {
    return CCRect(
        rect.getMinX() - padding, rect.getMinY() - padding,
        rect.size.width + padding * 2.f, rect.size.height + padding * 2.f
    );
}

bool overlaps(CCRect const& a, CCRect const& b) {
    return a.getMinX() < b.getMaxX() && a.getMaxX() > b.getMinX() &&
        a.getMinY() < b.getMaxY() && a.getMaxY() > b.getMinY();
}

std::vector<CCPoint> makeHazardPolygon(ScannedObject const& object, float padding) {
    // Radius hazards (notably saws) use Geometry Dash's circle-collision path.
    // Use the live world-space centre and the object's scaled collision radius.
    if (object.usesCircle && object.collisionRadius > 0.f) {
        constexpr int segments = 32;
        const float radius = object.collisionRadius + padding;
        std::vector<CCPoint> points;
        points.reserve(segments);
        for (int i = 0; i < segments; ++i) {
            const float angle = (2.f * static_cast<float>(M_PI) *
                static_cast<float>(i)) / static_cast<float>(segments);
            points.push_back(ccp(
                object.circleCenter.x + std::cos(angle) * radius,
                object.circleCenter.y + std::sin(angle) * radius
            ));
        }
        return points;
    }

    // Prefer the game's oriented collision box for rotated hazards.
    if (object.usesOrientedBox && object.collisionPolygon.size() == 4) {
        std::vector<CCPoint> points;
        points.reserve(4);
        float cx = 0.f, cy = 0.f;
        for (auto const& point : object.collisionPolygon) {
            cx += point.x * 0.25f;
            cy += point.y * 0.25f;
        }
        for (auto const& point : object.collisionPolygon) {
            float dx = point.x - cx, dy = point.y - cy;
            float length = std::sqrt(dx * dx + dy * dy);
            float scale = length > 0.001f ? (length + padding) / length : 1.f;
            points.push_back(ccp(cx + dx * scale, cy + dy * scale));
        }
        return points;
    }

    CCRect rect = paddedRect(object.rect, padding);
    return {
        ccp(rect.getMinX(), rect.getMinY()),
        ccp(rect.getMinX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMinY())
    };
}
}

void CollisionScanner::scan(GJBaseGameLayer* layer, CCRect const& area) {
    m_objects.clear();
    if (!layer || !layer->m_objects) return;

    unsigned int count = layer->m_objects->count();
    for (unsigned int i = 0; i < count; ++i) {
        auto* object = static_cast<GameObject*>(layer->m_objects->objectAtIndex(i));
        if (!object) continue;

        CCRect rect = object->getObjectRect();
        if (rect.size.width <= 0.f || rect.size.height <= 0.f || !overlaps(rect, area))
            continue;

        ScannedObject scanned;
        scanned.objectID = object->m_objectID;
        scanned.rect = rect;
        scanned.isLethal = std::find(
            layer->m_hazardCollisionObjects.begin(),
            layer->m_hazardCollisionObjects.end(),
            object
        ) != layer->m_hazardCollisionObjects.end();

        // Geometry Dash routes objects with m_objectRadius through
        // playerCircleCollision instead of ordinary rectangle collision.
        scanned.collisionRadius = object->m_objectRadius;
        if (scanned.collisionRadius > 0.f) {
            scanned.collisionRadius *= std::max(object->m_scaleX, object->m_scaleY);
            scanned.circleCenter = object->getRealPosition();
            scanned.usesCircle = true;
        } else {
            scanned.usesOrientedBox = object->m_shouldUseOuterOb;
            if (scanned.usesOrientedBox) {
                if (auto* oriented = object->getOrientedBox()) {
                    for (auto const& corner : oriented->m_corners)
                        scanned.collisionPolygon.push_back(corner);
                }
            }
        }
        m_objects.push_back(std::move(scanned));
    }
}

void CollisionScanner::clear() { m_objects.clear(); }

std::vector<ScannedObject> const& CollisionScanner::getObjects() const {
    return m_objects;
}

std::vector<ScannedObject> CollisionScanner::getHazards() const {
    std::vector<ScannedObject> result;
    for (auto const& object : m_objects)
        if (object.isLethal) result.push_back(object);
    return result;
}

std::vector<CCRect> CollisionScanner::getDangerRegions(float padding) const {
    std::vector<CCRect> result;
    for (auto const& object : m_objects) {
        if (!object.isLethal) continue;
        if (object.usesCircle) {
            const float radius = object.collisionRadius + padding;
            result.emplace_back(object.circleCenter.x - radius,
                object.circleCenter.y - radius, radius * 2.f, radius * 2.f);
        } else {
            result.push_back(paddedRect(object.rect, padding));
        }
    }
    return result;
}

std::vector<std::vector<CCPoint>>
CollisionScanner::getDangerPolygons(float padding) const {
    std::vector<std::vector<CCPoint>> result;
    for (auto const& object : m_objects) {
        if (!object.isLethal) continue;
        auto polygon = makeHazardPolygon(object, padding);
        if (polygon.size() >= 3) result.push_back(std::move(polygon));
    }
    return result;
}

std::vector<CCRect> CollisionScanner::getHazardFreeCells(
    CCRect const& area, float padding, float cellSize
) const {
    std::vector<CCRect> result;
    if (cellSize < 4.f) cellSize = 4.f;
    if (area.size.width <= 0.f || area.size.height <= 0.f) return result;

    std::vector<CCRect> hazards;
    for (auto const& object : m_objects) {
        if (!object.isLethal) continue;
        if (object.usesCircle) {
            const float radius = object.collisionRadius + padding;
            hazards.emplace_back(object.circleCenter.x - radius,
                object.circleCenter.y - radius, radius * 2.f, radius * 2.f);
        } else {
            hazards.push_back(paddedRect(object.rect, padding));
        }
    }

    int columns = std::min(160, static_cast<int>(std::ceil(area.size.width / cellSize)));
    int rows = std::min(100, static_cast<int>(std::ceil(area.size.height / cellSize)));
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            float left = area.getMinX() + x * cellSize;
            float bottom = area.getMinY() + y * cellSize;
            CCRect cell(left, bottom,
                std::min(cellSize, area.getMaxX() - left),
                std::min(cellSize, area.getMaxY() - bottom));
            bool blocked = false;
            for (auto const& hazard : hazards) {
                if (overlaps(cell, hazard)) { blocked = true; break; }
            }
            if (!blocked) result.push_back(cell);
        }
    }
    return result;
}

std::size_t CollisionScanner::getObjectCount() const { return m_objects.size(); }

std::size_t CollisionScanner::getHazardCount() const {
    std::size_t count = 0;
    for (auto const& object : m_objects)
        if (object.isLethal) ++count;
    return count;
}
