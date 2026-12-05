
#include "CollisionScanner.hpp"

#include <algorithm>
#include <cmath>

bool CollisionScanner::isHazardID(int objectID) const {
    switch (objectID) {
        // Standard spikes.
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

        // Original saw blades.
        case 88:
        case 89:
        case 98:

        // Original black hazards.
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

        // Saw blades.
        case 1705:
        case 1706:
        case 1707:

        // Spike blades.
        case 1708:
        case 1709:
        case 1710:

        // Other black hazards.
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

        // Gear blades.
        case 1734:
        case 1735:
        case 1736:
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

std::vector<CCRect> CollisionScanner::getDangerRegions(
    float padding
) const {
    std::vector<CCRect> regions;

    for (auto const& object : m_objects) {
        if (!object.isLethal)
            continue;

        regions.emplace_back(
            object.rect.getMinX() - padding,
            object.rect.getMinY() - padding,
            object.rect.size.width + padding * 2.f,
            object.rect.size.height + padding * 2.f
        );
    }

    return regions;
}

std::vector<std::vector<CCPoint>>
CollisionScanner::getDangerPolygons(float padding) const {
    std::vector<std::vector<CCPoint>> polygons;

    for (auto const& object : m_objects) {
        if (!object.isLethal)
            continue;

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

        // Saw blades and gear blades.
        bool isSaw =
            object.objectID == 88 ||
            object.objectID == 89 ||
            object.objectID == 98 ||
            (object.objectID >= 1705 && object.objectID <= 1707) ||
            (object.objectID >= 1734 && object.objectID <= 1736) ||
            (object.objectID >= 675 && object.objectID <= 677);

        // Spike blades.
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
                    centerX + std::cos(angle) * radiusX * radiusFactor,
                    centerY + std::sin(angle) * radiusY * radiusFactor
                ));
            }
        }
        // Standard upward-facing spikes.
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
        // Fallback for hazards whose shape is not classified yet.
        else {
            polygon.push_back(ccp(minX, minY));
            polygon.push_back(ccp(minX, maxY));
            polygon.push_back(ccp(maxX, maxY));
            polygon.push_back(ccp(maxX, minY));
        }

        polygons.push_back(std::move(polygon));
    }

    return polygons;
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
