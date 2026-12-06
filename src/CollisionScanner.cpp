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

std::vector<CCPoint> makeHazardPolygon(ScannedObject const& object, CCSize padding) {
    // Radius hazards (notably saws) use Geometry Dash's circle-collision path.
    // Use the live world-space centre and the object's scaled collision radius.
    if (object.usesCircle && object.collisionRadius > 0.f) {
        constexpr int segments = 48;
        const float radius = object.collisionRadius;
        std::vector<CCPoint> points;
        points.reserve(segments);
        for (int i = 0; i < segments; ++i) {
            const float angle = (6.28318530718f *
                static_cast<float>(i)) / static_cast<float>(segments);
            points.push_back(ccp(
                object.circleCenter.x + std::cos(angle) * (radius + std::fabs(std::cos(angle)) * padding.width + std::fabs(std::sin(angle)) * padding.height),
                object.circleCenter.y + std::sin(angle) * (radius + std::fabs(std::cos(angle)) * padding.width + std::fabs(std::sin(angle)) * padding.height)
            ));
        }
        return points;
    }

    // Prefer the game's oriented collision box for rotated hazards.
    // Offset each edge along its true outward normal so the safety margin
    // stays consistent around the whole box (radial corner expansion does not).
    if (object.usesOrientedBox && object.collisionPolygon.size() == 4) {
        auto const& source = object.collisionPolygon;
        float twiceArea = 0.f;
        for (std::size_t i = 0; i < source.size(); ++i) {
            auto const& a = source[i];
            auto const& b = source[(i + 1) % source.size()];
            twiceArea += a.x * b.y - b.x * a.y;
        }
        const float orientation = twiceArea >= 0.f ? 1.f : -1.f;

        struct OffsetLine {
            CCPoint point;
            CCPoint direction;
        };
        OffsetLine lines[4];

        for (std::size_t i = 0; i < 4; ++i) {
            const CCPoint a = source[i];
            const CCPoint b = source[(i + 1) % 4];
            const float dx = b.x - a.x;
            const float dy = b.y - a.y;
            const float length = std::sqrt(dx * dx + dy * dy);
            if (length < 0.001f) return source;

            // For CCW polygons the outward normal points right; reverse
            // it for clockwise corner order.
            const CCPoint normal = ccp(
                orientation * dy / length,
                -orientation * dx / length
            );
            const float support = std::fabs(normal.x) * padding.width +
                                  std::fabs(normal.y) * padding.height;
            lines[i] = {ccp(a.x + normal.x * support,
                            a.y + normal.y * support), ccp(dx, dy)};
        }

        std::vector<CCPoint> points;
        points.reserve(4);
        for (std::size_t i = 0; i < 4; ++i) {
            const auto& previous = lines[(i + 3) % 4];
            const auto& current = lines[i];
            const float cross = previous.direction.x * current.direction.y -
                                previous.direction.y * current.direction.x;
            if (std::fabs(cross) < 0.001f) {
                points.push_back(lines[i].point);
                continue;
            }
            const float qx = current.point.x - previous.point.x;
            const float qy = current.point.y - previous.point.y;
            const float t = (qx * current.direction.y -
                             qy * current.direction.x) / cross;
            points.push_back(ccp(
                previous.point.x + t * previous.direction.x,
                previous.point.y + t * previous.direction.y
            ));
        }
        return points;
    }

    CCRect rect(object.rect.getMinX() - padding.width,
                object.rect.getMinY() - padding.height,
                object.rect.size.width + padding.width * 2.f,
                object.rect.size.height + padding.height * 2.f);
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
CollisionScanner::getDangerPolygons(CCSize padding) const {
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
