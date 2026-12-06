
#include "CollisionScanner.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

CCRect paddedRect(CCRect const& rect, float padding) {
    return CCRect(
        rect.getMinX() - padding,
        rect.getMinY() - padding,
        rect.size.width + padding * 2.f,
        rect.size.height + padding * 2.f
    );
}

bool overlaps(CCRect const& a, CCRect const& b) {
    return
        a.getMinX() < b.getMaxX() &&
        a.getMaxX() > b.getMinX() &&
        a.getMinY() < b.getMaxY() &&
        a.getMaxY() > b.getMinY();
}

std::vector<CCPoint> makeHazardPolygon(
    ScannedObject const& object,
    float padding
) {
    // Prefer the game's oriented collision box. It preserves rotation and
    // actual object bounds instead of guessing a triangle/circle from IDs.
    if (object.usesOrientedBox && object.collisionPolygon.size() == 4) {
        std::vector<CCPoint> points;
        points.reserve(4);

        float cx = 0.f;
        float cy = 0.f;
        for (auto const& point : object.collisionPolygon) {
            cx += point.x * 0.25f;
            cy += point.y * 0.25f;
        }

        for (auto const& point : object.collisionPolygon) {
            float dx = point.x - cx;
            float dy = point.y - cy;
            float length = std::sqrt(dx * dx + dy * dy);
            float scale = length > 0.001f
                ? (length + padding) / length
                : 1.f;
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

// Geometry Dash maintains the authoritative hazard-collision list on
// GJBaseGameLayer. Use that list instead of guessing from object IDs. This
// includes custom-sized and less common hazard objects that the old switch
// could silently miss.
// Scanning

void CollisionScanner::scan(
    GJBaseGameLayer* layer,
    CCRect const& area
) {
    m_objects.clear();

    if (!layer || !layer->m_objects)
        return;

    unsigned int count = layer->m_objects->count();

    for (unsigned int i = 0; i < count; ++i) {
        auto* object = static_cast<GameObject*>(
            layer->m_objects->objectAtIndex(i)
        );

        if (!object)
            continue;

        CCRect rect = object->getObjectRect();

        if (rect.size.width <= 0.f || rect.size.height <= 0.f)
            continue;

        if (!overlaps(rect, area))
            continue;

        ScannedObject scanned;
        scanned.objectID = object->m_objectID;
        scanned.rect = rect;
        // Geometry Dash only uses the oriented box for collision when this
        // flag is enabled. Otherwise its collision path uses the axis-aligned
        // object rectangle, so drawing an OBB here would overstate danger.
        scanned.usesOrientedBox = object->m_shouldUseOuterOb;
        if (scanned.usesOrientedBox) {
            if (auto* oriented = object->getOrientedBox()) {
                for (auto const& corner : oriented->m_corners)
                    scanned.collisionPolygon.push_back(corner);
            }
        }
        scanned.isLethal = std::find(
            layer->m_hazardCollisionObjects.begin(),
            layer->m_hazardCollisionObjects.end(),
            object
        ) != layer->m_hazardCollisionObjects.end();

        m_objects.push_back(scanned);
    }
}

void CollisionScanner::clear() {
    m_objects.clear();
}

std::vector<ScannedObject> const&
CollisionScanner::getObjects() const {
    return m_objects;
}

std::vector<ScannedObject>
CollisionScanner::getHazards() const {
    std::vector<ScannedObject> result;

    for (auto const& object : m_objects) {
        if (object.isLethal)
            result.push_back(object);
    }

    return result;
}

std::vector<CCRect> CollisionScanner::getDangerRegions(
    float padding
) const {
    std::vector<CCRect> result;

    for (auto const& object : m_objects) {
        if (object.isLethal)
            result.push_back(paddedRect(object.rect, padding));
    }

    return result;
}

// Return individual hazard polygons. Never merge them with a convex hull.

std::vector<std::vector<CCPoint>>
CollisionScanner::getDangerPolygons(float padding) const {
    std::vector<std::vector<CCPoint>> result;

    for (auto const& object : m_objects) {
        if (!object.isLethal)
            continue;

        auto polygon = makeHazardPolygon(object, padding);

        if (polygon.size() >= 3)
            result.push_back(std::move(polygon));
    }

    return result;
}

// Grid approximation of space not intersecting detected hazards.

std::vector<CCRect> CollisionScanner::getHazardFreeCells(
    CCRect const& area,
    float padding,
    float cellSize
) const {
    std::vector<CCRect> result;

    if (cellSize < 4.f)
        cellSize = 4.f;

    if (area.size.width <= 0.f || area.size.height <= 0.f)
        return result;

    std::vector<CCRect> hazards;

    for (auto const& object : m_objects) {
        if (object.isLethal)
            hazards.push_back(paddedRect(object.rect, padding));
    }

    int columns = static_cast<int>(
        std::ceil(area.size.width / cellSize)
    );

    int rows = static_cast<int>(
        std::ceil(area.size.height / cellSize)
    );

    // Bound work if an unusually large scan area is supplied.
    columns = std::min(columns, 160);
    rows = std::min(rows, 100);

    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            float left = area.getMinX() + x * cellSize;
            float bottom = area.getMinY() + y * cellSize;

            CCRect cell(
                left,
                bottom,
                std::min(cellSize, area.getMaxX() - left),
                std::min(cellSize, area.getMaxY() - bottom)
            );

            bool blocked = false;

            for (auto const& hazard : hazards) {
                if (overlaps(cell, hazard)) {
                    blocked = true;
                    break;
                }
            }

            if (!blocked)
                result.push_back(cell);
        }
    }

    return result;
}

// Counts

std::size_t CollisionScanner::getObjectCount() const {
    return m_objects.size();
}

std::size_t CollisionScanner::getHazardCount() const {
    std::size_t count = 0;

    for (auto const& object : m_objects) {
        if (object.isLethal)
            ++count;
    }

    return count;
}
