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

float cross(CCPoint const& origin, CCPoint const& a, CCPoint const& b) {
    return
        (a.x - origin.x) * (b.y - origin.y) -
        (a.y - origin.y) * (b.x - origin.x);
}

// Convex hull of the Minkowski point cloud. Adding the four corners of
// the player's half-extent rectangle to every obstacle vertex expands
// the obstacle by the complete player hitbox.
std::vector<CCPoint> convexHull(std::vector<CCPoint> points) {
    if (points.size() <= 3)
        return points;

    std::sort(points.begin(), points.end(),
        [](CCPoint const& a, CCPoint const& b) {
            if (a.x != b.x) return a.x < b.x;
            return a.y < b.y;
        });

    std::vector<CCPoint> hull;
    for (auto const& point : points) {
        while (hull.size() >= 2 &&
            cross(hull[hull.size() - 2], hull.back(), point) <= 0.f) {
            hull.pop_back();
        }
        hull.push_back(point);
    }

    std::size_t lowerSize = hull.size();
    for (int i = static_cast<int>(points.size()) - 2; i >= 0; --i) {
        auto const& point = points[static_cast<std::size_t>(i)];
        while (hull.size() > lowerSize + 1 &&
            cross(hull[hull.size() - 2], hull.back(), point) <= 0.f) {
            hull.pop_back();
        }
        hull.push_back(point);
    }

    if (hull.size() > 1)
        hull.pop_back();

    return hull;
}

std::vector<CCPoint> expandForPlayer(
    std::vector<CCPoint> const& obstacle,
    float halfWidth,
    float halfHeight
) {
    if (obstacle.size() < 3)
        return {};

    halfWidth = std::max(0.f, halfWidth);
    halfHeight = std::max(0.f, halfHeight);

    CCPoint offsets[4] = {
        ccp(-halfWidth, -halfHeight),
        ccp(-halfWidth, halfHeight),
        ccp(halfWidth, halfHeight),
        ccp(halfWidth, -halfHeight)
    };

    std::vector<CCPoint> cloud;
    cloud.reserve(obstacle.size() * 4);

    for (auto const& vertex : obstacle) {
        for (auto const& offset : offsets)
            cloud.push_back(ccp(vertex.x + offset.x, vertex.y + offset.y));
    }

    return convexHull(std::move(cloud));
}

std::vector<CCPoint> makeHazardPolygon(
    ScannedObject const& object,
    float padding
) {
    CCRect rect = paddedRect(object.rect, padding);

    float minX = rect.getMinX();
    float maxX = rect.getMaxX();
    float minY = rect.getMinY();
    float maxY = rect.getMaxY();

    float centerX = (minX + maxX) * 0.5f;
    float centerY = (minY + maxY) * 0.5f;

    bool isSaw =
        object.objectID == 88 ||
        object.objectID == 89 ||
        object.objectID == 98 ||
        (object.objectID >= 1705 && object.objectID <= 1707) ||
        (object.objectID >= 1734 && object.objectID <= 1736) ||
        (object.objectID >= 675 && object.objectID <= 677);

    bool isSpike =
        object.objectID == 8 ||
        object.objectID == 103 ||
        (object.objectID >= 177 && object.objectID <= 179) ||
        (object.objectID >= 216 && object.objectID <= 218) ||
        object.objectID == 392 ||
        object.objectID == 458;

    std::vector<CCPoint> points;

    if (isSaw) {
        float rx = (maxX - minX) * 0.5f;
        float ry = (maxY - minY) * 0.5f;

        for (int i = 0; i < 32; ++i) {
            float angle = 6.28318530718f * i / 32.f;
            float factor = (i % 2 == 0) ? 1.f : 0.82f;

            points.push_back(ccp(
                centerX + std::cos(angle) * rx * factor,
                centerY + std::sin(angle) * ry * factor
            ));
        }
    }
    else if (isSpike) {
        points.push_back(ccp(minX, minY));
        points.push_back(ccp(centerX, maxY));
        points.push_back(ccp(maxX, minY));
    }
    else {
        points.push_back(ccp(minX, minY));
        points.push_back(ccp(minX, maxY));
        points.push_back(ccp(maxX, maxY));
        points.push_back(ccp(maxX, minY));
    }

    return points;
}

} // namespace

bool CollisionScanner::isHazardID(int id) const {
    switch (id) {
        case 8: case 103:
        case 177: case 178: case 179:
        case 216: case 217: case 218:
        case 392: case 458:
        case 88: case 89: case 98:
        case 9: case 39: case 61:
        case 243: case 244:
        case 363: case 364: case 365: case 366:
        case 367: case 368:
        case 397: case 398: case 399:
        case 421: case 422: case 446: case 447:
        case 667: case 675: case 676: case 677:
        case 720: case 768: case 989: case 991:
        case 1705: case 1706: case 1707:
        case 1708: case 1709: case 1710:
        case 1711: case 1712: case 1713: case 1714:
        case 1715: case 1716: case 1717: case 1718:
        case 1719: case 1720: case 1721: case 1722:
        case 1723: case 1724: case 1725: case 1726:
        case 1727: case 1728: case 1729: case 1730:
        case 1731: case 1732: case 1733:
        case 1734: case 1735: case 1736:
            return true;
        default:
            return false;
    }
}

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
        scanned.isLethal = isHazardID(object->m_objectID);
        m_objects.push_back(scanned);
    }
}

void CollisionScanner::clear() {
    m_objects.clear();
}

std::vector<ScannedObject> const& CollisionScanner::getObjects() const {
    return m_objects;
}

std::vector<ScannedObject> CollisionScanner::getHazards() const {
    std::vector<ScannedObject> result;
    for (auto const& object : m_objects) {
        if (object.isLethal)
            result.push_back(object);
    }
    return result;
}

std::vector<CCRect> CollisionScanner::getDangerRegions(float padding) const {
    std::vector<CCRect> result;
    for (auto const& object : m_objects) {
        if (object.isLethal)
            result.push_back(paddedRect(object.rect, padding));
    }
    return result;
}

std::vector<std::vector<CCPoint>> CollisionScanner::getDangerPolygons(
    float playerHalfWidth,
    float playerHalfHeight,
    float extraPadding
) const {
    std::vector<std::vector<CCPoint>> result;

    for (auto const& object : m_objects) {
        if (!object.isLethal)
            continue;

        auto obstacle = makeHazardPolygon(object, extraPadding);
        auto expanded = expandForPlayer(
            obstacle,
            playerHalfWidth,
            playerHalfHeight
        );

        if (expanded.size() >= 3)
            result.push_back(std::move(expanded));
    }

    return result;
}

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

    int columns = static_cast<int>(std::ceil(area.size.width / cellSize));
    int rows = static_cast<int>(std::ceil(area.size.height / cellSize));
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
