
#include "CollisionScanner.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace {

float cross(
    CCPoint const& o,
    CCPoint const& a,
    CCPoint const& b
) {
    return
        (a.x - o.x) * (b.y - o.y) -
        (a.y - o.y) * (b.x - o.x);
}

std::vector<CCPoint> makeConvexHull(
    std::vector<CCPoint> points
) {
    if (points.size() <= 2)
        return points;

    std::sort(
        points.begin(),
        points.end(),
        [](CCPoint const& a, CCPoint const& b) {
            if (a.x != b.x)
                return a.x < b.x;
            return a.y < b.y;
        }
    );

    std::vector<CCPoint> hull;

    for (auto const& point : points) {
        while (
            hull.size() >= 2 &&
            cross(
                hull[hull.size() - 2],
                hull.back(),
                point
            ) <= 0.f
        ) {
            hull.pop_back();
        }

        hull.push_back(point);
    }

    std::size_t lowerSize = hull.size();

    for (
        int i = static_cast<int>(points.size()) - 2;
        i >= 0;
        --i
    ) {
        auto const& point = points[i];

        while (
            hull.size() > lowerSize &&
            cross(
                hull[hull.size() - 2],
                hull.back(),
                point
            ) <= 0.f
        ) {
            hull.pop_back();
        }

        hull.push_back(point);
    }

    if (hull.size() > 1)
        hull.pop_back();

    return hull;
}

bool rectanglesTouch(
    CCRect const& a,
    CCRect const& b
) {
    return
        a.getMinX() <= b.getMaxX() &&
        a.getMaxX() >= b.getMinX() &&
        a.getMinY() <= b.getMaxY() &&
        a.getMaxY() >= b.getMinY();
}

CCRect paddedRect(
    CCRect const& rect,
    float padding
) {
    return CCRect(
        rect.getMinX() - padding,
        rect.getMinY() - padding,
        rect.size.width + padding * 2.f,
        rect.size.height + padding * 2.f
    );
}

std::vector<CCPoint> makeHazardPolygon(
    ScannedObject const& object,
    float padding
) {
    CCRect const& rect = object.rect;

    float minX = rect.getMinX() - padding;
    float maxX = rect.getMaxX() + padding;
    float minY = rect.getMinY() - padding;
    float maxY = rect.getMaxY() + padding;

    float centerX = (minX + maxX) * 0.5f;
    float centerY = (minY + maxY) * 0.5f;

    float radiusX = (maxX - minX) * 0.5f;
    float radiusY = (maxY - minY) * 0.5f;

    std::vector<CCPoint> polygon;

    bool isSaw =
        object.objectID == 88 ||
        object.objectID == 89 ||
        object.objectID == 98 ||
        (object.objectID >= 1705 && object.objectID <= 1707) ||
        (object.objectID >= 1734 && object.objectID <= 1736) ||
        (object.objectID >= 675 && object.objectID <= 677);

    bool isSpikeBlade =
        object.objectID >= 1708 &&
        object.objectID <= 1710;

    if (isSaw || isSpikeBlade) {
        int segments = isSpikeBlade ? 16 : 32;

        for (int i = 0; i < segments; i++) {
            float angle =
                6.28318530718f *
                static_cast<float>(i) /
                static_cast<float>(segments);

            float radiusFactor =
                (i % 2 == 0) ? 1.f : 0.78f;

            polygon.push_back(ccp(
                centerX +
                    std::cos(angle) *
                    radiusX *
                    radiusFactor,
                centerY +
                    std::sin(angle) *
                    radiusY *
                    radiusFactor
            ));
        }
    }
    else if (
        object.objectID == 8 ||
        object.objectID == 103 ||
        object.objectID == 177 ||
        object.objectID == 178 ||
        object.objectID == 179 ||
        object.objectID == 216 ||
        object.objectID == 217 ||
        object.objectID == 218 ||
        object.objectID == 392 ||
        object.objectID == 458
    ) {
        polygon.push_back(ccp(minX, minY));
        polygon.push_back(ccp(centerX, maxY));
        polygon.push_back(ccp(maxX, minY));
    }
    else {
        polygon.push_back(ccp(minX, minY));
        polygon.push_back(ccp(minX, maxY));
        polygon.push_back(ccp(maxX, maxY));
        polygon.push_back(ccp(maxX, minY));
    }

    return polygon;
}

}

// ============================================================
// Hazard identification
// ============================================================

bool CollisionScanner::isHazardID(int objectID) const {
    switch (objectID) {
        case 8:
        case 103:
        case 177:
        case 178:
        case 179:
        case 216:
        case 217:
        case 218:
        case 392:
        case 458:

        case 88:
        case 89:
        case 98:

        case 9:
        case 39:
        case 61:
        case 243:
        case 244:
        case 363:
        case 364:
        case 365:
        case 366:
        case 367:
        case 368:
        case 397:
        case 398:
        case 399:
        case 421:
        case 422:
        case 446:
        case 447:
        case 667:
        case 675:
        case 676:
        case 677:
        case 720:
        case 768:
        case 989:
        case 991:

        case 1705:
        case 1706:
        case 1707:

        case 1708:
        case 1709:
        case 1710:

        case 1711:
        case 1712:
        case 1713:
        case 1714:
        case 1715:
        case 1716:
        case 1717:
        case 1718:
        case 1719:
        case 1720:
        case 1721:
        case 1722:
        case 1723:
        case 1724:
        case 1725:
        case 1726:
        case 1727:
        case 1728:
        case 1729:
        case 1730:
        case 1731:
        case 1732:
        case 1733:

        case 1734:
        case 1735:
        case 1736:
            return true;

        default:
            return false;
    }
}

// ============================================================
// Scanning
// ============================================================

void CollisionScanner::scan(
    GJBaseGameLayer* layer,
    CCRect const& area
) {
    m_objects.clear();

    if (!layer || !layer->m_objects)
        return;

    unsigned int count = layer->m_objects->count();

    for (unsigned int i = 0; i < count; i++) {
        auto* object = static_cast<GameObject*>(
            layer->m_objects->objectAtIndex(i)
        );

        if (!object)
            continue;

        CCRect rect = object->getObjectRect();

        if (
            rect.size.width <= 0.f ||
            rect.size.height <= 0.f
        ) {
            continue;
        }

        bool overlaps =
            rect.getMaxX() >= area.getMinX() &&
            rect.getMinX() <= area.getMaxX() &&
            rect.getMaxY() >= area.getMinY() &&
            rect.getMinY() <= area.getMaxY();

        if (!overlaps)
            continue;

        ScannedObject scanned;

        scanned.objectID = object->m_objectID;
        scanned.rect = rect;
        scanned.isLethal = isHazardID(
            object->m_objectID
        );

        m_objects.push_back(scanned);
    }
}

void CollisionScanner::clear() {
    m_objects.clear();
}

// ============================================================
// Object access
// ============================================================

std::vector<ScannedObject> const&
CollisionScanner::getObjects() const {
    return m_objects;
}

std::vector<ScannedObject>
CollisionScanner::getHazards() const {
    std::vector<ScannedObject> hazards;

    for (auto const& object : m_objects) {
        if (object.isLethal)
            hazards.push_back(object);
    }

    return hazards;
}

// ============================================================
// Danger rectangles
// ============================================================

std::vector<CCRect> CollisionScanner::getDangerRegions(
    float padding
) const {
    std::vector<CCRect> regions;

    for (auto const& object : m_objects) {
        if (!object.isLethal)
            continue;

        regions.push_back(
            paddedRect(object.rect, padding)
        );
    }

    return regions;
}

// ============================================================
// Connected danger polygons
// ============================================================

std::vector<std::vector<CCPoint>>
CollisionScanner::getDangerPolygons(float padding) const {
    std::vector<ScannedObject> hazards;

    for (auto const& object : m_objects) {
        if (object.isLethal)
            hazards.push_back(object);
    }

    std::vector<std::vector<CCPoint>> result;

    if (hazards.empty())
        return result;

    std::vector<CCRect> bounds;
    std::vector<std::vector<CCPoint>> shapes;

    for (auto const& hazard : hazards) {
        bounds.push_back(
            paddedRect(hazard.rect, padding)
        );

        shapes.push_back(
            makeHazardPolygon(hazard, padding)
        );
    }

    std::vector<bool> visited(
        hazards.size(),
        false
    );

    // Find connected groups of touching danger regions.
    for (
        std::size_t start = 0;
        start < hazards.size();
        start++
    ) {
        if (visited[start])
            continue;

        std::vector<std::size_t> group;
        std::vector<std::size_t> pending;

        pending.push_back(start);
        visited[start] = true;

        while (!pending.empty()) {
            std::size_t current = pending.back();
            pending.pop_back();

            group.push_back(current);

            for (
                std::size_t other = 0;
                other < hazards.size();
                other++
            ) {
                if (visited[other])
                    continue;

                if (
                    rectanglesTouch(
                        bounds[current],
                        bounds[other]
                    )
                ) {
                    visited[other] = true;
                    pending.push_back(other);
                }
            }
        }

        // Keep the original hazard shape when it is alone.
        if (group.size() == 1) {
            result.push_back(
                shapes[group[0]]
            );

            continue;
        }

        // Combine nearby hazards into one connected shape.
        std::vector<CCPoint> combinedPoints;

        for (std::size_t index : group) {
            for (auto const& point : shapes[index]) {
                combinedPoints.push_back(point);
            }
        }

        auto connectedShape = makeConvexHull(
            std::move(combinedPoints)
        );

        if (connectedShape.size() >= 3) {
            result.push_back(
                std::move(connectedShape)
            );
        }
    }

    return result;
}

// ============================================================
// Counts
// ============================================================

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
